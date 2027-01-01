// SPDX-License-Identifier: GPL-3.0-or-later
// Renders a station for tools/mix_measure.py: 32-bit float stereo at 48000 Hz, as the engine gives it
// (the player's clamp and 16 bits are not applied), and a log of the sections. See docs/MIXING.md.
// usage: mix-render STATION SEED FROM_S SECONDS OUT.f32 OUT.log [MASK [MASTER]]
//   MASK    instruments that sound, one bit per Inst, hex (default 7FF)
//   MASTER  the tracker's master fader, hex, in place of C0, with the limiter's input gain at x1: for a
//           render that stays under the limiter
#include <cstdio>
#include <cstdlib>
#include <string>

#include "radio.h"
#include "songcore/host.h"

int main(int argc, char** argv) {
    if (argc < 7) { std::fprintf(stderr, "usage: see tools/mix_render.cpp\n"); return 64; }
    const int profile = radio::find_profile(argv[1]);
    if (profile < 0) { std::fprintf(stderr, "unknown station %s\n", argv[1]); return 64; }
    const uint64_t seed = std::strtoull(argv[2], nullptr, 10);
    const int64_t from = static_cast<int64_t>(std::atoi(argv[3])) * radio::RATE;
    const int64_t total = static_cast<int64_t>(std::atoi(argv[4])) * radio::RATE;
    if (argc > 7) radio::solo_mask = static_cast<uint32_t>(std::strtoul(argv[7], nullptr, 16));
    const int master = argc > 8 ? static_cast<int>(std::strtol(argv[8], nullptr, 16)) : -1;
    std::FILE* out = std::fopen(argv[5], "wb");
    std::FILE* log = std::fopen(argv[6], "w");
    if (!out || !log) return 1;
    radio::Radio r(seed, ".", profile, from);
    constexpr int CHUNK = 4 * radio::BLOCK;
    static float audio[CHUNK * 2];
    std::fprintf(log, "limiter %d\n", radio::profiles()[static_cast<size_t>(profile)].limiter);
    std::string last;
    uint64_t units = 0;
    for (int64_t at = 0; at < total; at += CHUNK) {
        // Before the block, and again after each new unit (which sends the profile's settings).
        if (master >= 0 && (at == 0 || r.units_started() != units)) {
            units = r.units_started();
            r.host().edit_project().masterVolume = master;
            r.host().edit_project().limiterPreGain = 0;
            r.host().push_globals();
        }
        r.render(audio, CHUNK);
        std::fwrite(audio, sizeof(float), CHUNK * 2, out);
        const auto j = songcore::json::parse(r.state_json());
        const std::string section = j.at("section").get<std::string>();
        if (section != last) std::fprintf(log, "%lld %s\n", static_cast<long long>(at), section.c_str());
        last = section;
    }
    return std::fclose(out) != 0 || std::fclose(log) != 0;
}
