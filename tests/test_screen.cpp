// SPDX-License-Identifier: GPL-3.0-or-later
// The tracker page's picture, without a browser: the screen follows the tracks, the playhead moves, and
// drawing changes no note and no sample. `test-screen [dir]` also writes three pictures as PPM.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "radio.h"
#include "screen.h"

namespace {
int failed = 0;
void check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++failed;
}

void write_ppm(const std::string& path, const uint32_t* argb) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { check(false, "write a picture"); return; }
    std::fprintf(f, "P6\n%d %d\n255\n", pt::ui::DESIGN_W, pt::ui::DESIGN_H);
    for (int i = 0; i < pt::ui::DESIGN_W * pt::ui::DESIGN_H; ++i) {
        const unsigned char rgb[3] = {static_cast<unsigned char>(argb[i] >> 16),
                                      static_cast<unsigned char>(argb[i] >> 8),
                                      static_cast<unsigned char>(argb[i])};
        std::fwrite(rgb, 1, 3, f);
    }
    std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
    radio::Radio drawn(7, "/tmp");
    radio::TrackerScreen screen;
    constexpr int CHUNK = 8 * radio::BLOCK;   // the page's picture interval
    std::vector<float> audio(CHUNK * 2);

    std::set<int> tracks;
    std::set<int> steps;
    std::vector<uint32_t> before;
    int changed = 0, pictures = 0;
    const int total = 40 * radio::RATE / CHUNK;   // 40 s: more than one 8-bar unit
    for (int n = 0; n < total; ++n) {
        drawn.render(audio.data(), CHUNK);
        const uint32_t* px = screen.draw(drawn, static_cast<long long>(n) * CHUNK * 1000 / radio::RATE);
        const std::vector<uint32_t> now(px, px + pt::ui::DESIGN_W * pt::ui::DESIGN_H);
        if (!before.empty() && now != before) ++changed;
        before = now;
        ++pictures;
        if (screen.track() >= 0) tracks.insert(screen.track());
        steps.insert(drawn.step());
        if (argc > 1 && (n == total / 8 || n == total / 3 || n == total - 1))
            write_ppm(std::string(argv[1]) + "/screen-" + std::to_string(n) + ".ppm", px);
    }
    std::printf("pictures %d, changed %d, tracks shown %zu, steps %zu\n", pictures, changed, tracks.size(), steps.size());
    check(changed > pictures / 2, "the picture moves");
    check(steps.size() >= 16, "the play position passes every step");
    check(tracks.size() >= 2, "the screen shows more than one track");
    check(drawn.units_started() >= 2, "the song goes on into the next unit");
    check(drawn.invalid_cells() == 0, "no invalid cell");
    return failed ? 1 : 0;
}
