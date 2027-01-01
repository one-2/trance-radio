// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// What the apps need to show a monkey that claps in time: where the cymbal hits are in the rendered stream,
// and a short name for each station. No engine, so the test builds without one.
#include <algorithm>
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

// The clap: the steps where a hat, a cymbal or noise starts (cymbal_hit, src/gen/unit.h).
class BeatClock {
  public:
    // Call after each rendered block. `start` = frames rendered before the block, `step` = Radio::step(),
    // `hit` = Radio::hit(), `bpm` = the tempo. True when a step with a hit began in this block; the clock
    // then keeps its frame.
    bool add(int64_t start, int frames, int step, bool hit, int bpm) {
        if (step < 0 || step == last_) return false;
        last_ = step;
        if (!hit) return false;
        hits_[count_++ % hits_.size()] = {start + frames / 2, bpm};
        return true;
    }

    // How far apart the cymbals are at frame `heard`: 0 = they meet (on a hit), 1 = fully open. It follows
    // the distance to the nearest hit. Hits up to a beat apart make one arc from one to the next. Across a
    // longer gap the cymbals open over half a beat, stay open, and close over the last half beat. The next
    // hit is known only once it is rendered: rendering is half a second or more ahead of hearing.
    float opening(int64_t heard, int rate = 48000) const {
        const uint64_t size = hits_.size();
        const uint64_t oldest = count_ > size ? count_ - size : 0;
        uint64_t i = count_;   // after the newest hit that is not later than `heard`
        while (i > oldest && hits_[(i - 1) % size].frame > heard) --i;
        const Hit* past = i > oldest ? &hits_[(i - 1) % size] : nullptr;
        const Hit* next = i < count_ ? &hits_[i % size] : nullptr;
        if (!past && !next) return 1.0f;
        const int bpm = (past ? past : next)->bpm;
        const int64_t beat = int64_t{60} * rate / (bpm > 0 ? bpm : 120);
        const int64_t span = past && next ? std::min(next->frame - past->frame, beat) : beat;
        const int64_t distance = std::min(past ? heard - past->frame : beat, next ? next->frame - heard : beat);
        // Closed for half a picture of a 60 Hz screen on each side, so that one picture shows them met.
        if (distance <= rate / 120) return 0.0f;
        return std::sin(3.14159265f * std::min(static_cast<float>(distance) / static_cast<float>(span), 0.5f));
    }

  private:
    struct Hit {
        int64_t frame;
        int bpm;
    };
    std::array<Hit, 256> hits_{};   // 21 s of 16th hits at 180 BPM; an app renders about 1 s ahead
    uint64_t count_ = 0;
    int last_ = -1;
};

}  // namespace radio
