// SPDX-License-Identifier: GPL-3.0-or-later
// The radio itself. A station that is joined in the middle (Radio's `from`) must be where the same station
// is after rendering to there. And no voice may be cut: a step in the audio at a block edge. Also prints
// how long a join takes.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "beat.h"
#include "radio.h"
#include "songcore/host.h"

namespace {
int failed = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (!ok) ++failed;
}

constexpr int CHUNK = 4 * radio::BLOCK;
constexpr int64_t SECOND = radio::RATE / CHUNK * CHUNK;
float audio[CHUNK * 2];

std::string where(radio::Radio& r) {
    const auto j = songcore::json::parse(r.state_json());
    std::string s;
    for (const char* k : {"section", "unit_in_section", "section_units", "bar", "key", "bpm"}) s += j.at(k).dump() + " ";
    return s;
}

// A note cut in the middle leaves one jump between the last frame of a block and the first of the next,
// with smooth audio on both sides. A drum's onset is not smooth after it.
struct Cuts {
    std::vector<float> mono;
    int count() const {
        const auto bend = [&](size_t i) { return std::fabs(mono[i + 1] - 2 * mono[i] + mono[i - 1]); };
        int cuts = 0;
        for (size_t edge = radio::BLOCK; edge + 20 < mono.size(); edge += radio::BLOCK) {
            const float jump = std::min(bend(edge - 1), bend(edge));
            if (jump < 0.04f) continue;
            float around = 0;
            for (size_t i = 2; i <= 16; ++i) around = std::max({around, bend(edge - i), bend(edge + i - 1)});
            if (around < jump / 3) ++cuts;
        }
        return cuts;
    }
};
// The hits that the apps record, against the hat, cymbal and noise cells of the units that a second
// composer with the same seed writes: each such step once, at its frame, and no other step.
size_t hits_match_cells(uint64_t seed, int station, const std::string& name) {
    constexpr int UNITS = 24;
    radio::Radio r(seed, ".", station);
    radio::Composer composer(seed, station);
    radio::Controls controls;
    controls.profile = station;
    auto u = std::make_unique<radio::Unit>();
    radio::BeatClock clock;
    std::vector<int64_t> expected, got;
    std::vector<int> unitOf;   // of each expected hit; -1 in a unit's first bar
    size_t kicksAlone = 0;
    int64_t end = 0;
    for (int n = 0; n < UNITS; ++n) {
        composer.compose(*u, controls);
        const int64_t step = songcore::frames_per_step(u->bpm, radio::RATE);
        for (int bar = 0; bar < radio::BARS; ++bar)
            for (int s = 0; s < radio::STEPS; ++s, end += step) {
                bool hit = false;
                for (int t = 0; t < radio::TRACKS; ++t) hit = hit || radio::cymbal_hit(u->cells[t][bar][s]);
                if (hit) expected.push_back(end), unitOf.push_back(bar ? n : -1);
                else if (u->cells[radio::T_KICK][bar][s].note >= 0) ++kicksAlone;
            }
    }
    // To the middle of the last step: its hit is in, the first step of the next unit is not.
    for (int64_t rendered = 0; rendered < end - 2000; rendered += radio::BLOCK) {
        r.render(audio, radio::BLOCK);
        if (clock.add(rendered, radio::BLOCK, r.step(), r.hit(), r.bpm())) got.push_back(rendered + radio::BLOCK / 2);
    }
    size_t wrong = got.size() > expected.size() ? got.size() - expected.size() : expected.size() - got.size();
    // The frames, within each unit from its second bar: the sequencer has scheduled the first steps of a
    // unit at the tempo of the one before, so times from the start of the station drift by that.
    int64_t worst = 0, drift = 0;
    size_t first = 0;
    for (size_t i = 0; i < got.size() && i < expected.size(); ++i) {
        drift = std::max<int64_t>(drift, std::llabs(got[i] - expected[i]));
        if (unitOf[i] < 0) continue;
        if (unitOf[first] != unitOf[i]) first = i;
        const int64_t off = std::llabs((got[i] - got[first]) - (expected[i] - expected[first]));
        worst = std::max<int64_t>(worst, off);
        if (off > radio::BLOCK) ++wrong;
    }
    if (drift > 2 * radio::BLOCK) ++wrong;   // 11 ms
    check(wrong == 0, name + ": " + std::to_string(expected.size()) + " hat, cymbal and noise steps in " +
                          std::to_string(UNITS) + " units, " + std::to_string(got.size()) + " recorded, " +
                          std::to_string(wrong) + " wrong, at most " + std::to_string(worst) + " frames off within a unit, " +
                          std::to_string(drift) + " from the start; " +
                          std::to_string(kicksAlone) + " kick-only steps not recorded");
    return expected.size();
}
}  // namespace

// Arguments "first step" test every step-th station, so that CI can run them in parallel.
int main(int argc, char** argv) {
    const int first = argc > 2 ? std::atoi(argv[1]) : 0;
    const int step = argc > 2 ? std::atoi(argv[2]) : 1;
    const uint64_t seed = 1;
    const int stations = static_cast<int>(radio::profiles().size()) - 1;
    std::vector<double> joins;
    size_t allHits = 0;

    for (int station = 1 + first; station <= stations; station += step) {
        const std::string name = radio::profiles()[static_cast<size_t>(station)].name;
        const int64_t start = radio::station_start(seed, station);
        check(start >= 600LL * radio::RATE && start <= 4200LL * radio::RATE,
              name + ": starts " + std::to_string(start / radio::RATE) + " s into its programme");

        allHits += hits_match_cells(seed, station, name);

        radio::Radio played(seed, ".", station);
        std::unique_ptr<radio::Radio> early;   // joined at the first position, and then left playing
        Cuts cuts;
        int64_t at = 0;
        const auto play_to = [&](int64_t to) {
            for (; at < to; at += CHUNK) {
                played.render(audio, CHUNK);
                for (int i = 0; i < CHUNK; ++i) cuts.mono.push_back((audio[i * 2] + audio[i * 2 + 1]) / 2);
                if (early) early->render(audio, CHUNK);
            }
        };
        // Three positions, the last one 4 minutes in: many units, and some section changes.
        for (const int seconds : {47, 131, 240}) {
            const int64_t to = seconds * SECOND;
            play_to(to);
            radio::Radio joined(seed, ".", station, to);
            if (!early) early = std::make_unique<radio::Radio>(seed, ".", station, to);
            play_to(to + 2 * SECOND);   // a joined radio reports its position once it plays
            for (int64_t f = 0; f < 2 * SECOND; f += CHUNK) joined.render(audio, CHUNK);
            const std::string x = where(joined), y = where(played);
            check(x == y && joined.units_started() == played.units_started(),
                  name + " at " + std::to_string(seconds) + " s: joined " + x + "| rendered " + y);
        }
        check(where(*early) == where(played), name + ": still in step 3 minutes after a join");
        check(cuts.count() == 0, name + ": " + std::to_string(cuts.count()) + " cut notes in 240 s");

        // The time to change to this station: at its start point, and after 1, 2 and 4 hours on the page.
        for (const int hours : {0, 1, 2, 4})
            for (int n = 0; n < 3; ++n) {
                const auto t0 = std::chrono::steady_clock::now();
                radio::Radio r(seed + static_cast<uint64_t>(n), ".", station,
                               radio::station_start(seed + static_cast<uint64_t>(n), station) + hours * 3600 * SECOND);
                r.render(audio, CHUNK);
                joins.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 1000);
            }
    }
    check(allHits > 1000, "the stations have hits to compare");
    std::sort(joins.begin(), joins.end());
    std::printf("join up to 4 h after the load, n=%zu: median %.1f ms, min %.1f, max %.1f\n", joins.size(),
                joins[joins.size() / 2], joins.front(), joins.back());
    check(joins.back() < 1000, "a station change takes under 1 s");
    return failed ? 1 : 0;
}
