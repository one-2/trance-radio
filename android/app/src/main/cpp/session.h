// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The radio as the app plays it: float audio, and what the screen reads of it at the frame that is heard:
// the hit clock for the monkey, the audio and the state for the head unit. No JNI here.
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>

#include "beat.h"
#include "headunit.h"
#include "radio.h"

namespace app {

constexpr int CHUNK = 4 * radio::BLOCK;

// The radio's state from frame `frame` on.
struct Snapshot {
    int64_t frame = 0;
    int station = 0, bpm = 0, bar = 0, unit = 0, units = 0;
    std::string key, section;
};

constexpr int TAPE = 1 << 16;      // frames: 1.3 s, more than the app renders ahead of what is heard
constexpr int SNAPSHOTS = 64;      // one every 4 chunks: 5 s

// One audio thread at a time calls create-render-destroy; the screen reads at any time.
inline std::mutex g_mutex;
inline radio::BeatClock g_clock;
inline std::array<float, TAPE> g_tape{};           // mono
inline int64_t g_frames = 0;                       // frames of this session in the tape
inline std::array<Snapshot, SNAPSHOTS> g_states{};
inline uint64_t g_stateCount = 0;

class Session {
  public:
    // `station` is the radio's profile index, `from` the frame of its programme to start at.
    Session(uint64_t seed, int station, int64_t from = 0)
        : radio_(seed, ".", station, from), station_(station - radio::FIRST_STATION) {
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_clock = radio::BeatClock();
        g_frames = 0;
        g_stateCount = 0;
    }

    // CHUNK interleaved stereo frames.
    void render(float* out) {
        for (int done = 0; done < CHUNK; done += radio::BLOCK) {
            float* block = out + done * 2;
            radio_.render(block, radio::BLOCK);
            for (int i = 0; i < radio::BLOCK * 2; ++i)
                if (!std::isfinite(block[i])) block[i] = 0.0f;
            const int step = radio_.step();
            const bool hit = radio_.hit();
            const std::lock_guard<std::mutex> lock(g_mutex);
            g_clock.add(frames_, radio::BLOCK, step, hit, radio_.bpm());
            for (int i = 0; i < radio::BLOCK; ++i)
                g_tape[static_cast<size_t>((frames_ + i) % TAPE)] = (block[i * 2] + block[i * 2 + 1]) / 2;
            frames_ += radio::BLOCK;
            g_frames = frames_;
        }
        if (chunks_++ % 4 == 0) snapshot();
    }

  private:
    void snapshot() {
        const auto j = songcore::json::parse(radio_.state_json());
        Snapshot s;
        s.frame = chunks_ == 1 ? 0 : frames_;
        s.station = station_;
        s.bpm = j.at("bpm").get<int>();
        s.bar = j.at("bar").get<int>();
        s.unit = j.at("unit_in_section").get<int>();
        s.units = j.at("section_units").get<int>();
        s.key = j.at("key").get<std::string>();
        s.section = j.at("section").get<std::string>();
        const std::lock_guard<std::mutex> lock(g_mutex);
        g_states[g_stateCount++ % SNAPSHOTS] = std::move(s);
    }

    radio::Radio radio_;
    int station_;
    int64_t frames_ = 0;
    uint64_t chunks_ = 0;
};

inline float opening(int64_t heard) {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_clock.opening(heard, radio::RATE);
}

inline std::string title(int station) {
    const auto& all = radio::profiles();
    const size_t at = static_cast<size_t>(station + radio::FIRST_STATION);
    return at < all.size() ? radio::station_title(all[at].name) : "Headgun";
}

// The head unit's picture for the frame that is heard now; `heard` < 0 while there is none. `station`, `muted`,
// `mode` and `pressed` are the screen's. One thread (the screen's) calls this.
inline const uint8_t* draw_unit(face::HeadUnit& unit, int64_t heard, bool muted, int station, int bank, int mode,
                                uint32_t pressed, double seconds, bool wide) {
    float samples[face::SAMPLES] = {};
    face::State state;
    state.station = title(station);
    state.preset = station;
    state.bank = bank;
    state.stations = static_cast<int>(radio::profiles().size()) - radio::FIRST_STATION;
    state.muted = muted;
    state.mode = mode;
    state.pressed = pressed;
    if (heard >= 0) {
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (!muted) state.opening = g_clock.opening(heard, radio::RATE);
        for (int i = 0; !muted && i < face::SAMPLES; ++i) {
            const int64_t f = heard - face::SAMPLES + i;
            if (f >= 0 && f < g_frames && f >= g_frames - TAPE) samples[i] = g_tape[static_cast<size_t>(f % TAPE)];
        }
        // The newest state that has been heard.
        for (uint64_t n = g_stateCount; n > 0 && n + SNAPSHOTS > g_stateCount; --n) {
            const Snapshot& s = g_states[(n - 1) % SNAPSHOTS];
            if (s.frame > heard) continue;
            if (s.station == station) {
                state.bpm = s.bpm;
                state.bar = s.bar;
                state.unit = s.unit;
                state.units = s.units;
                state.key = s.key;
                state.section = s.section;
            } else {
                state.tuning = true;
            }
            break;
        }
    }
    return unit.draw(state, samples, seconds, wide);
}

}  // namespace app
