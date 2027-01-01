// SPDX-License-Identifier: GPL-3.0-or-later
// The head unit's picture, without a browser: the layout's buttons, the analyzer on known tones and on the
// radio's own audio, and each display mode. `test-headunit [dir]` also writes pictures as PNG.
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

// RGBA as a PNG, with the pixels stored uncompressed: no library needed.
void write_png(const std::string& path, const std::vector<uint8_t>& rgba, bool wide) {
    const face::Layout& l = face::layout(wide);
    const auto be = [](std::vector<uint8_t>& to, uint32_t v) {
        for (int shift = 24; shift >= 0; shift -= 8) to.push_back(static_cast<uint8_t>(v >> shift));
    };
    std::vector<uint8_t> raw;
    for (int y = 0; y < l.height; ++y) {
        raw.push_back(0);   // no filter
        const auto row = rgba.begin() + static_cast<std::ptrdiff_t>(y) * l.width * 4;
        raw.insert(raw.end(), row, row + l.width * 4);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    for (size_t at = 0; at < raw.size(); at += 0xFFFF) {
        const size_t n = std::min<size_t>(0xFFFF, raw.size() - at);
        z.push_back(at + n == raw.size() ? 1 : 0);
        for (const size_t v : {n, n ^ 0xFFFF}) {
            z.push_back(static_cast<uint8_t>(v));
            z.push_back(static_cast<uint8_t>(v >> 8));
        }
        z.insert(z.end(), raw.begin() + static_cast<std::ptrdiff_t>(at), raw.begin() + static_cast<std::ptrdiff_t>(at + n));
    }
    uint32_t a = 1, b = 0;
    for (const uint8_t v : raw) {
        a = (a + v) % 65521;
        b = (b + a) % 65521;
    }
    be(z, b << 16 | a);

    std::vector<uint8_t> file = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    const auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        be(file, static_cast<uint32_t>(data.size()));
        std::vector<uint8_t> body(type, type + 4);
        body.insert(body.end(), data.begin(), data.end());
        uint32_t crc = ~0u;
        for (const uint8_t v : body) {
            crc ^= v;
            for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        file.insert(file.end(), body.begin(), body.end());
        be(file, ~crc);
    };
    std::vector<uint8_t> header;
    be(header, static_cast<uint32_t>(l.width));
    be(header, static_cast<uint32_t>(l.height));
    header.insert(header.end(), {8, 6, 0, 0, 0});   // 8 bit, RGBA
    chunk("IHDR", header);
    chunk("IDAT", z);
    chunk("IEND", {});

    std::FILE* f = std::fopen(path.c_str(), "wb");
    const bool written = f && std::fwrite(file.data(), 1, file.size(), f) == file.size();
    if (f) std::fclose(f);
    if (!written) check(false, "write " + path);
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

    // A station's number, as the keys and the display show it.
    const std::pair<int, const char*> numbers[] = {{1, "00.01"},  {2, "00.10"},   {6, "01.10"},  {15, "11.11"},
                                                   {16, "100.00"}, {17, "100.01"}, {32, "1000.00"}};
    for (const auto& n : numbers)
        check(face::station_number(n.first) == n.second, "station " + std::to_string(n.first) + " is " + n.second);

    // A tone shows in its own part of the analyzer, and silence lets the bars fall.
    std::vector<float> tone(face::SAMPLES);
    face::State on;
    on.muted = false;                  // muted, the analyzer gets no audio
    const auto loudest = [&](float hz) {
        face::HeadUnit unit;
        for (int i = 0; i < face::SAMPLES; ++i) tone[i] = 0.5f * std::sin(6.2831853f * hz * i / face::RATE);
        unit.draw(on, tone.data(), 0.0, false);
        int most = 0;
        for (int b = 1; b < face::BANDS; ++b)
            if (unit.band(b) > unit.band(most)) most = b;
        for (int n = 1; n <= 40; ++n) unit.draw(on, nullptr, n * 0.05, false);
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
    s.station = "Superstition Records";   // the longest title
    s.key = "F# harmonic-minor";   // the longest key
    s.section = "breakdown";
    s.preset = 3;
    s.bpm = 138;
    s.bar = 3;
    s.unit = 2;
    s.units = 4;
    s.seed = 4294967295u;
    s.muted = false;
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
            if (argc > 1) write_png(std::string(argv[1]) + "/headunit-" + name + ".png", later, wide);
            modes.push_back(later);
        }
        check(modes[0] != modes[1] && modes[1] != modes[2] && modes[0] != modes[2], "the three modes differ");

        check(modes[0][static_cast<size_t>(l.width / 2) * 4 + 3] == 255 && modes[0][3] == 0,
              std::string(wide ? "wide" : "tall") + ": the top edge is solid in the middle, the corner is clear");

        face::HeadUnit a, b;
        s.mode = 0;
        const auto up = picture(a, s, mono.data(), 0.0, wide);
        s.pressed = 1u << face::DISP;
        const auto down = picture(b, s, mono.data(), 0.0, wide);
        s.pressed = 0;
        check(up != down && same_inside(up, down, l.width, l.buttons[face::DISP], true), "a held button changes itself only");

        // Every button: holding it changes its own rect only.
        bool own = true;
        for (int i = 0; i < face::BUTTONS; ++i) {
            face::HeadUnit d;
            s.pressed = 1u << i;
            const auto held = picture(d, s, mono.data(), 0.0, wide);
            own = own && held != up && same_inside(up, held, l.width, l.buttons[i], true);
        }
        s.pressed = 0;
        check(own, std::string(wide ? "wide" : "tall") + ": each held button shows it, in its own rect");

        // For the eye: the shortest and a middle station name.
        if (argc > 1)
            for (const char* station : {"Eye Q", "Harthouse"}) {
                face::HeadUnit d;
                face::State other = s;
                other.station = station;
                write_png(std::string(argv[1]) + "/headunit-" + (wide ? "wide-" : "tall-") + station + ".png",
                          picture(d, other, mono.data(), 0.0, wide), wide);
            }

        face::State muted = s;
        muted.muted = true;
        face::HeadUnit c, e;
        const auto quiet = picture(c, muted, mono.data(), 2.0, wide);
        bool flat = true;
        for (int b = 0; b < face::BANDS; ++b) flat = flat && c.band(b) == 0.0f;
        check(flat, std::string(wide ? "wide" : "tall") + ": muted, the analyzer is flat");
        muted.muted = false;
        check(!same_inside(quiet, picture(e, muted, mono.data(), 2.0, wide), l.width, l.buttons[face::MUTE], false),
              std::string(wide ? "wide" : "tall") + ": the mute key is lit while muted");
        if (argc > 1) write_png(std::string(argv[1]) + "/headunit-" + (wide ? "wide" : "tall") + "-muted.png", quiet, wide);
    }
    // Banks: the keys and the display show the bank; a key without a station looks different.
    for (const bool wide : {false, true}) {
        const face::Layout& l = face::layout(wide);
        face::State b;
        b.station = "Jam & Spoon";
        b.stations = 17;
        b.preset = 13;
        std::vector<std::vector<uint8_t>> banks;
        for (int bank = 0; bank < 3; ++bank) {
            face::HeadUnit d;
            b.bank = bank;
            banks.push_back(picture(d, b, nullptr, 0.0, wide));
            if (argc > 1)
                write_png(std::string(argv[1]) + "/headunit-" + (wide ? "wide" : "tall") + "-bank" + std::to_string(bank + 1) + ".png",
                          banks.back(), wide);
        }
        const std::string at = wide ? "wide" : "tall";
        check(!same_inside(banks[0], banks[1], l.width, l.display, false), at + ": the display shows the bank");
        // Station 14 is in bank 3: in banks 1 and 2 no key is lit, so only the number differs.
        check(!same_inside(banks[0], banks[1], l.width, l.buttons[face::PRESET1], false), at + ": the key shows its station's number");
        check(!same_inside(banks[0], banks[2], l.width, l.buttons[face::PRESET1 + 1], false), at + ": the bank's key is lit");
        check(!same_inside(banks[0], banks[2], l.width, l.buttons[face::PRESET1 + 5], false), at + ": a key without a station is dim");
    }
    check(radio.invalid_cells() == 0, "no invalid cell");
    return failed ? 1 : 0;
}
