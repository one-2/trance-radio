// SPDX-License-Identifier: GPL-3.0-or-later
// The head unit's picture, without a browser: the layout's buttons, the analyzer on known tones and on the
// radio's own audio, and each display mode. `test-headunit [dir]` also writes pictures as PPM.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "beat.h"
#include "headunit.h"
#include "radio.h"

namespace {
int failed = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str());
    if (!ok) ++failed;
}

std::vector<uint8_t> picture(face::HeadUnit& unit, const face::State& s, const float* samples, double t, bool wide) {
    const uint8_t* p = unit.draw(s, samples, t, wide);
    const face::Layout& l = face::layout(wide);
    return std::vector<uint8_t>(p, p + l.width * l.height * 4);
}

void write_ppm(const std::string& path, const std::vector<uint8_t>& rgba, bool wide) {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { check(false, "write " + path); return; }
    const face::Layout& l = face::layout(wide);
    std::fprintf(f, "P6\n%d %d\n255\n", l.width, l.height);
    for (size_t i = 0; i < rgba.size(); i += 4) std::fwrite(&rgba[i], 1, 3, f);
    std::fclose(f);
}

bool same_inside(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, int width, const face::Rect& r, bool outside) {
    const int height = static_cast<int>(a.size()) / 4 / width;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const bool in = x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
            if (in == outside) continue;
            for (int k = 0; k < 4; ++k)
                if (a[(y * width + x) * 4 + k] != b[(y * width + x) * 4 + k]) return false;
        }
    return true;
}

bool apart(const face::Rect& a, const face::Rect& b) {
    return a.x + a.w <= b.x || b.x + b.w <= a.x || a.y + a.h <= b.y || b.y + b.h <= a.y;
}
}  // namespace

int main(int argc, char** argv) {
    for (const bool wide : {false, true}) {
        const face::Layout& l = face::layout(wide);
        bool ok = l.width <= pt::ui::DESIGN_W && l.height <= pt::ui::DESIGN_H;
        for (int i = 0; i < face::BUTTONS; ++i) {
            const face::Rect& r = l.buttons[i];
            // 52 picture pixels are 44 screen units at a scale of 0.847.
            ok = ok && r.w >= 52 && r.h >= 52 && r.x >= 0 && r.y >= 0 && r.x + r.w <= l.width && r.y + r.h <= l.height;
            ok = ok && apart(r, l.display);
            for (int j = 0; j < i; ++j) ok = ok && apart(r, l.buttons[j]);
        }
        check(ok, std::string(wide ? "wide" : "tall") + ": buttons are large, inside, apart and off the display");
    }

    // A tone shows in its own part of the analyzer, and silence lets the bars fall.
    std::vector<float> tone(face::SAMPLES);
    const auto loudest = [&](float hz) {
        face::HeadUnit unit;
        for (int i = 0; i < face::SAMPLES; ++i) tone[i] = 0.5f * std::sin(6.2831853f * hz * i / face::RATE);
        unit.draw(face::State{}, tone.data(), 0.0, false);
        int most = 0;
        for (int b = 1; b < face::BANDS; ++b)
            if (unit.band(b) > unit.band(most)) most = b;
        for (int n = 1; n <= 40; ++n) unit.draw(face::State{}, nullptr, n * 0.05, false);
        check(unit.band(most) == 0.0f, "silence empties the bar");
        return most;
    };
    const int bass = loudest(80), mid = loudest(1000), treble = loudest(8000);
    std::printf("loudest band: 80 Hz %d, 1 kHz %d, 8 kHz %d\n", bass, mid, treble);
    check(bass < mid && mid < treble, "higher tones are further right");

    // The radio's own audio, as a page would pass it: the newest SAMPLES frames, mono.
    radio::Radio radio(7, "/tmp", radio::FIRST_STATION);
    constexpr int CHUNK = 8 * radio::BLOCK;
    static_assert(CHUNK == face::SAMPLES, "one chunk is one window");
    std::vector<float> stereo(CHUNK * 2), mono(face::SAMPLES);
    const auto listen = [&](double seconds) {
        for (int n = 0; n < static_cast<int>(seconds * radio::RATE / CHUNK); ++n) radio.render(stereo.data(), CHUNK);
        for (int i = 0; i < CHUNK; ++i) mono[i] = (stereo[i * 2] + stereo[i * 2 + 1]) / 2;
    };
    listen(20);

    face::State s;
    s.station = "Shingo Nakamura";   // the longest title
    s.key = "F# harmonic-minor";   // the longest key
    s.section = "breakdown";
    s.preset = 3;
    s.bpm = 138;
    s.bar = 3;
    s.unit = 2;
    s.units = 4;
    s.seed = 4294967295u;
    s.playing = true;
    s.opening = 0.1f;

    const char* const names[face::MODES] = {"bars", "scope", "tunnel"};
    for (const bool wide : {false, true}) {
        const face::Layout& l = face::layout(wide);
        std::vector<std::vector<uint8_t>> modes;
        for (int mode = 0; mode < face::MODES; ++mode) {
            face::HeadUnit unit;
            s.mode = mode;
            picture(unit, s, mono.data(), 0.0, wide);
            const auto first = picture(unit, s, mono.data(), 3.0, wide);
            listen(0.5);
            const auto later = picture(unit, s, mono.data(), 3.5, wide);
            const std::string name = std::string(wide ? "wide-" : "tall-") + names[mode];
            check(!same_inside(first, later, l.width, l.display, false), name + ": the display moves");
            check(same_inside(first, later, l.width, l.display, true), name + ": nothing outside the display moves");
            if (argc > 1) write_ppm(std::string(argv[1]) + "/headunit-" + name + ".ppm", later, wide);
            modes.push_back(later);
        }
        check(modes[0] != modes[1] && modes[1] != modes[2] && modes[0] != modes[2], "the three modes differ");

        face::HeadUnit a, b;
        s.mode = 0;
        const auto up = picture(a, s, mono.data(), 0.0, wide);
        s.pressed = 1u << face::DISP;
        const auto down = picture(b, s, mono.data(), 0.0, wide);
        s.pressed = 0;
        check(up != down && same_inside(up, down, l.width, l.buttons[face::DISP], true), "a held button changes itself only");

        face::State stopped;
        stopped.station = "Eye Q";
        face::HeadUnit c;
        const auto idle = picture(c, stopped, nullptr, 2.0, wide);
        if (argc > 1) write_ppm(std::string(argv[1]) + "/headunit-" + (wide ? "wide" : "tall") + "-stopped.ppm", idle, wide);
    }
    check(radio.invalid_cells() == 0, "no invalid cell");
    return failed ? 1 : 0;
}
