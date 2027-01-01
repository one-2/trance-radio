// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The radio as the app plays it: float audio, and the beat clock that the monkey reads. No JNI here.
#include <cmath>
#include <cstdint>
#include <mutex>

#include "beat.h"
#include "radio.h"

namespace app {

constexpr int CHUNK = 4 * radio::BLOCK;

// One audio thread at a time calls create-render-destroy; the screen calls opening() at any time.
inline std::mutex g_clockMutex;
inline radio::BeatClock g_clock;

class Session {
  public:
    Session(uint64_t seed, int station) : radio_(seed, ".", station) {
        const std::lock_guard<std::mutex> lock(g_clockMutex);
        g_clock = radio::BeatClock();
    }

    // CHUNK interleaved stereo frames.
    void render(float* out) {
        for (int done = 0; done < CHUNK; done += radio::BLOCK) {
            float* block = out + done * 2;
            radio_.render(block, radio::BLOCK);
            for (int i = 0; i < radio::BLOCK * 2; ++i)
                if (!std::isfinite(block[i])) block[i] = 0.0f;
            const int step = radio_.step();
            const std::lock_guard<std::mutex> lock(g_clockMutex);
            g_clock.add(frames_, radio::BLOCK, step, radio_.bpm());
            frames_ += radio::BLOCK;
        }
    }

    // Heard from the next 8-bar unit.
    void set_station(int station) {
        const auto& all = radio::profiles();
        if (station < 0 || station >= static_cast<int>(all.size())) return;
        radio_.command("{\"cmd\":\"set_profile\",\"name\":\"" + all[static_cast<size_t>(station)].name + "\"}");
    }

  private:
    radio::Radio radio_;
    int64_t frames_ = 0;
};

inline float opening(int64_t heard) {
    const std::lock_guard<std::mutex> lock(g_clockMutex);
    return g_clock.opening(heard, radio::RATE);
}

}  // namespace app
