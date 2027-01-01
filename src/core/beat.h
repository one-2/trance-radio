// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// What the apps need to show a monkey that claps in time: where the beats are in the rendered stream,
// and a short name for each station. No engine, so the test builds without one.
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace radio {

// A listener's station 0 is this profile: the default, "radio", is not offered as a station.
constexpr int FIRST_STATION = 1;

inline std::string station_title(const std::string& profile) {
    static const char* const titles[][2] = {
        {"radio", "Trance Radio"},        {"eye-q", "Eye Q"},
        {"harthouse", "Harthouse"},     {"logic", "Logic"},
        {"shingo-nakamura", "Shingo Nakamura"},
        {"tangerine-dream", "Tangerine Dream"}, {"tdj", "TDJ"},
        {"kraftwerk", "Kraftwerk"},     {"orbital", "Orbital"},
        {"superstition", "Superstition Records"}, {"oliver-lieb", "Oliver Lieb"},
        {"resistance-d", "Resistance D"}, {"klaus-schulze", "Klaus Schulze"},
        {"torsten-fenslau", "Torsten Fenslau"}, {"jam-and-spoon", "Jam & Spoon"},
        {"james-holden", "James Holden"}, {"john-tejada", "John Tejada"},
        {"capricorn", "Capricorn"},
    };
    for (const auto& t : titles)
        if (profile == t[0]) return t[1];
    return profile;
}

class BeatClock {
  public:
    // Call after each rendered block. `start` = frames rendered before the block, `step` = Radio::step().
    // True when a beat (every fourth step) began in this block; the clock then keeps its frame.
    bool add(int64_t start, int frames, int step, int bpm) {
        if (step < 0) return false;
        const int beat = step / 4;
        if (beat == last_) return false;
        last_ = beat;
        beats_[count_++ % beats_.size()] = {start + frames / 2, bpm};
        return true;
    }

    // How far apart the cymbals are at frame `heard`: 0 = they meet (on a beat), 1 = fully open.
    // The next beat is the recorded one (rendering is ahead of hearing), else the tempo says where it is.
    float opening(int64_t heard, int rate = 48000) const {
        const uint64_t size = beats_.size();
        const uint64_t oldest = count_ > size ? count_ - size : 0;
        for (uint64_t i = count_; i > oldest; --i) {
            const Beat& b = beats_[(i - 1) % size];
            if (b.frame > heard) continue;
            const int64_t period = i < count_ ? beats_[i % size].frame - b.frame
                                              : int64_t{60} * rate / (b.bpm > 0 ? b.bpm : 120);
            const float phase = static_cast<float>(heard - b.frame) / static_cast<float>(period);
            return phase < 1.0f ? std::sin(3.14159265f * phase) : 0.0f;
        }
        return 1.0f;   // nothing heard yet
    }

  private:
    struct Beat {
        int64_t frame;
        int bpm;
    };
    std::array<Beat, 64> beats_{};   // 26 s at 145 BPM; an app renders under 1 s ahead
    uint64_t count_ = 0;
    int last_ = -1;
};

}  // namespace radio
