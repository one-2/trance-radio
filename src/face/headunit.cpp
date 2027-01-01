// SPDX-License-Identifier: GPL-3.0-or-later
#include "headunit.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "ui/theme.h"

namespace face {

using pt::ui::Argb;
using pt::ui::Canvas;
using pt::ui::TextSize;

namespace {

constexpr float PI = 3.14159265f;

// The display's colours are the tracker's CLASSIC theme.
const pt::ui::Theme& theme() {
    static const pt::ui::Theme t = pt::ui::theme_classic();
    return t;
}

// The faceplate and its keycaps: the tracker's touch skin, in flat colours.
constexpr Argb PLATE = 0xFF454D5A, PLATE_LIGHT = 0xFF7C8696, PLATE_DARK = 0xFF2A303A;
constexpr Argb WELL = 0xFF000000, CAP = 0xFF667080, CAP_LIGHT = 0xFFA6AFBD, CAP_LIP = 0xFF39404B;
constexpr Argb CAP_DOWN = 0xFF505968, INK = 0xFFFFFFFF;

constexpr float PEAK_HOLD = 0.5f;   // seconds

Layout make_layout(bool wide) {
    Layout l{};
    if (!wide) {
        l.width = 360;
        l.height = 404;
        l.display = {14, 14, 332, 196};
        for (int i = 0; i < 4; ++i) l.buttons[i] = {9 + i * 87, 222, 81, 56};
        for (int i = 0; i < STATIONS; ++i) l.buttons[PRESET1 + i] = {9 + (i % 3) * 116, 286 + (i / 3) * 58, 110, 52};
    } else {
        l.width = 640;
        l.height = 332;
        l.display = {14, 14, 612, 182};
        for (int i = 0; i < 4; ++i) l.buttons[i] = {11 + i * 156, 208, 150, 52};
        for (int i = 0; i < STATIONS; ++i) l.buttons[PRESET1 + i] = {11 + i * 104, 268, 98, 52};
    }
    return l;
}

// In place, n a power of two.
void fft(float* re, float* im, int n) {
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j |= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        const float a = -2.0f * PI / static_cast<float>(len);
        const float wr = std::cos(a), wi = std::sin(a);
        for (int i = 0; i < n; i += len) {
            float cr = 1.0f, ci = 0.0f;
            for (int k = 0; k < len / 2; ++k) {
                const int p = i + k, q = p + len / 2;
                const float xr = re[q] * cr - im[q] * ci, xi = re[q] * ci + im[q] * cr;
                re[q] = re[p] - xr;
                im[q] = im[p] - xi;
                re[p] += xr;
                im[p] += xi;
                const float next = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = next;
            }
        }
    }
}

float finite(float v) { return std::isfinite(v) ? std::max(-1.0f, std::min(1.0f, v)) : 0.0f; }

void text_right(Canvas& c, const std::string& text, int right, int y, Argb color, TextSize size = TextSize::NORMAL) {
    c.text(text, right - c.text_width(text, size), y, color, size);
}

}  // namespace

const Layout& layout(bool wide) {
    static const Layout tall = make_layout(false), broad = make_layout(true);
    return wide ? broad : tall;
}

void HeadUnit::analyze(const float* samples, float dt) {
    float re[SAMPLES] = {}, im[SAMPLES] = {};
    if (samples)
        for (int i = 0; i < SAMPLES; ++i)
            re[i] = finite(samples[i]) * (0.5f - 0.5f * std::cos(2.0f * PI * static_cast<float>(i) / SAMPLES));
    fft(re, im, SAMPLES);

    const float low = 40.0f, high = 16000.0f, perBin = static_cast<float>(RATE) / SAMPLES;
    int from = static_cast<int>(low / perBin) + 1;
    for (int b = 0; b < BANDS; ++b) {
        const float top = low * std::pow(high / low, static_cast<float>(b + 1) / BANDS);
        const int to = std::max(from + 1, static_cast<int>(top / perBin));   // each band its own bins
        float most = 0.0f;
        for (int k = from; k < to && k < SAMPLES / 2; ++k) most = std::max(most, std::hypot(re[k], im[k]));
        from = to;
        // A full-scale sine is SAMPLES / 4 under this window. 60 dB from the floor to the top.
        const float db = 20.0f * std::log10(most / (SAMPLES / 4.0f) + 1e-9f);
        const float v = std::max(0.0f, std::min(1.0f, (db + 60.0f) / 60.0f));

        bars_[b] = std::max(v, bars_[b] - 1.8f * dt);   // up at once, down slowly
        if (bars_[b] >= peaks_[b]) {
            peaks_[b] = bars_[b];
            held_[b] = 0.0f;
        } else if ((held_[b] += dt) > PEAK_HOLD) {
            peaks_[b] = std::max(bars_[b], peaks_[b] - 0.7f * dt);
        }
    }
}

void HeadUnit::draw_button(const Rect& r, const std::string& label, bool down, bool lit, bool led) {
    const int sink = down ? 3 : 0;
    canvas_.fill_rect(r.x, r.y, r.w, r.h, WELL);
    canvas_.fill_rect(r.x + 3, r.y + 2 + sink, r.w - 6, r.h - 5 - sink, CAP_LIP);
    const int x = r.x + 6, y = r.y + 3 + sink, w = r.w - 12, h = r.h - 13;
    canvas_.fill_rect(x, y, w, h, down ? CAP_DOWN : CAP);
    canvas_.fill_rect(x, y, w, 1, CAP_LIGHT);
    canvas_.fill_rect(x, y, 1, h, CAP_LIGHT);
    canvas_.text(label, x + (w - canvas_.text_width(label)) / 2, y + 7, lit ? theme().rowCursor : INK);
    // The lamp of the chosen preset, and of PLAY while it plays.
    if (led) canvas_.fill_rect(x + (w - 22) / 2, y + h - 8, 22, 3, theme().meterLow);
}

void HeadUnit::draw_bars(const Rect& r) {
    const int step = r.w / BANDS, w = step - 2, left = r.x + (r.w - step * BANDS + 2) / 2;
    constexpr int CELL = 5;   // 4 px lit, 1 dark
    const int cells = r.h / CELL;
    for (int b = 0; b < BANDS; ++b) {
        const int x = left + b * step;
        const int lit = static_cast<int>(bars_[b] * static_cast<float>(cells) + 0.5f);
        for (int i = 0; i < cells; ++i) {
            const Argb on = i >= cells * 5 / 6 ? theme().meterHigh : i >= cells * 2 / 3 ? theme().meterMid : theme().meterLow;
            canvas_.fill_rect(x, r.y + r.h - (i + 1) * CELL, w, CELL - 1, i < lit ? on : theme().meterBackground);
        }
        const int peak = static_cast<int>(peaks_[b] * static_cast<float>(cells) + 0.5f);
        if (peak > 0) canvas_.fill_rect(x, r.y + r.h - peak * CELL, w, 2, theme().textValue);
    }
}

void HeadUnit::draw_scope(const Rect& r, const float* samples) {
    const int middle = r.y + r.h / 2;
    canvas_.fill_rect(r.x, middle, r.w, 1, theme().vizCenterLine);
    constexpr int DOT = 3, WINDOW = SAMPLES / 2;
    // Starts where the wave goes up through zero, so a steady tone stands still.
    int start = 0;
    for (int i = 1; samples && i < SAMPLES - WINDOW; ++i)
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f) { start = i; break; }
    int before = middle;
    for (int x = 0; x + DOT <= r.w; x += DOT) {
        const float v = samples ? finite(samples[start + x * WINDOW / r.w] * 2.0f) : 0.0f;
        const int y = middle - static_cast<int>(v * static_cast<float>(r.h / 2 - DOT));
        const int top = x ? std::min(before, y) : y, bottom = x ? std::max(before, y) : y;
        canvas_.fill_rect(r.x + x, top, DOT, bottom - top + DOT, theme().vizWave);
        before = y;
    }
}

// Frames fly out of the middle: faster with the bass, brighter on the beat.
void HeadUnit::draw_tunnel(const Rect& r, const State& s, float dt) {
    const float bass = (bars_[0] + bars_[1] + bars_[2] + bars_[3]) / 4.0f;
    const float beat = s.playing ? 1.0f - s.opening : 0.0f;
    travel_ = std::fmod(travel_ + dt * (s.playing ? 0.25f + bass : 0.05f), 1.0f);
    const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    constexpr int FRAMES = 7;
    const Argb colors[3] = {theme().textTitle, theme().rowSelection, theme().rowCursor};
    for (int i = 0; i < FRAMES; ++i) {
        float z = static_cast<float>(i) / FRAMES + travel_;
        const int n = (i + FRAMES - (z >= 1.0f ? FRAMES : 0)) % FRAMES;   // a frame keeps its colour
        z = std::fmod(z, 1.0f);
        const float near = z * z;
        const int w = static_cast<int>(near * static_cast<float>(r.w)), h = static_cast<int>(near * static_cast<float>(r.h));
        if (w < 4 || h < 4) continue;
        const Argb color = pt::ui::darken(colors[(n + FRAMES) % 3], 0.25f + 0.55f * z + 0.2f * beat);
        canvas_.stroke_rect(cx - w / 2, cy - h / 2, w, h, color, beat > 0.7f ? 4 : 2);
    }
    // One block for each band, on a ring that turns and swells with that band.
    for (int b = 0; b < BANDS; ++b) {
        const float a = 2.0f * PI * (static_cast<float>(b) / BANDS + travel_ / 3.0f);
        const float out = 0.15f + 0.8f * bars_[b];
        const int x = cx + static_cast<int>(std::cos(a) * out * static_cast<float>(r.w / 2 - 4));
        const int y = cy + static_cast<int>(std::sin(a) * out * static_cast<float>(r.h / 2 - 4));
        canvas_.fill_rect(x - 3, y - 3, 6, 6, theme().textValue);
    }
}

void HeadUnit::draw_display(const State& s, const float* samples, const Rect& r, double seconds, float dt) {
    const pt::ui::Theme& t = theme();
    const Canvas::ClipScope inside(canvas_, r.x, r.y, r.w, r.h);
    canvas_.fill_rect(r.x, r.y, r.w, r.h, t.background);
    const int left = r.x + 6, right = r.x + r.w - 6;

    const std::string preset = "P" + std::to_string(s.preset + 1);
    canvas_.text(s.station, left, r.y + 6, t.textTitle);
    text_right(canvas_, preset, right, r.y + 6, t.rowCursor);

    canvas_.text(s.bpm > 0 ? std::to_string(s.bpm) + " BPM" : "--- BPM", left, r.y + 28, t.textValue);
    // The longest mode name does not fit beside the BPM.
    std::string key = s.key.empty() ? "--" : s.key;
    const size_t harmonic = key.find("harmonic-minor");
    if (harmonic != std::string::npos) key.replace(harmonic, std::string::npos, "harm min");
    text_right(canvas_, key, right, r.y + 28, t.textValue);

    std::string section = !s.playing ? "STOPPED" : s.tuning ? "TUNING" : s.section.empty() ? "LOADING" : s.section;
    const bool known = s.playing && !s.tuning && !s.section.empty();
    if (known) section += " " + std::to_string(s.unit) + "/" + std::to_string(s.units);
    canvas_.text(section, left, r.y + 52, t.textParam, TextSize::SMALL);
    text_right(canvas_, known ? "BAR " + std::to_string(s.bar) + "/8" : "BAR -/8", right, r.y + 52, t.textParam,
               TextSize::SMALL);

    const Rect picture = {left, r.y + 72, r.w - 12, r.h - 100};
    if (s.mode == 1) draw_scope(picture, samples);
    else if (s.mode == 2) draw_tunnel(picture, s, dt);
    else draw_bars(picture);

    // The line that scrolls: it enters from the right, and starts over for a new station.
    if (s.station != scrollStation_) {
        scrollStation_ = s.station;
        scrollFrom_ = seconds;
    }
    std::string line = s.playing ? "NOW PLAYING " + s.station : s.station + " - PRESS PLAY";
    if (known) line += " - " + s.section + " IN " + s.key + " AT " + std::to_string(s.bpm) + " BPM";
    if (s.seed) line += " - SEED " + std::to_string(s.seed);
    line += " - ENDLESS GENERATED TRANCE";
    const int y = r.y + r.h - 22;
    const int loop = canvas_.text_width(line) + r.w;
    const int gone = static_cast<int>(std::fmod((seconds - scrollFrom_) * 55.0 + r.w * 0.75, static_cast<double>(loop)));
    canvas_.fill_rect(r.x, y - 5, r.w, 1, t.vizCenterLine);
    canvas_.text(line, r.x + r.w - gone, y, t.vizWave);
}

const uint8_t* HeadUnit::draw(const State& state, const float* samples, double seconds, bool wide) {
    const Layout& l = layout(wide);
    const float dt = last_ < 0 ? 1.0f / 60 : static_cast<float>(std::max(0.0, std::min(0.1, seconds - last_)));
    last_ = seconds;
    analyze(samples, dt);

    canvas_.fill_rect(0, 0, l.width, l.height, PLATE);
    canvas_.fill_rect(0, 0, l.width, 2, PLATE_LIGHT);   // the edge the monkey sits on
    canvas_.fill_rect(0, 0, 2, l.height, PLATE_LIGHT);
    canvas_.fill_rect(l.width - 2, 0, 2, l.height, PLATE_DARK);
    canvas_.fill_rect(0, l.height - 3, l.width, 3, PLATE_DARK);
    const Rect& d = l.display;
    canvas_.fill_rect(d.x - 6, d.y - 6, d.w + 12, d.h + 12, PLATE_DARK);
    canvas_.fill_rect(d.x - 6, d.y + d.h + 4, d.w + 12, 2, PLATE_LIGHT);
    canvas_.fill_rect(d.x - 3, d.y - 3, d.w + 6, d.h + 6, WELL);
    draw_display(state, samples, d, seconds, dt);

    for (int i = 0; i < BUTTONS; ++i) {
        const bool preset = i >= PRESET1;
        const bool chosen = preset && i - PRESET1 == state.preset;
        const std::string label = preset ? std::to_string(i - PRESET1 + 1)
                                  : i == PREV ? "<<" : i == NEXT ? ">>" : i == DISP ? "DISP"
                                  : state.playing ? "STOP" : "PLAY";
        draw_button(l.buttons[i], label, (state.pressed >> i) & 1u, chosen, chosen || (i == PLAY && state.playing));
    }

    out_.resize(static_cast<size_t>(l.width) * static_cast<size_t>(l.height) * 4);
    const uint32_t* px = canvas_.pixels();
    uint8_t* out = out_.data();
    for (int y = 0; y < l.height; ++y)
        for (int x = 0; x < l.width; ++x) {
            const uint32_t p = px[y * pt::ui::DESIGN_W + x];
            *out++ = static_cast<uint8_t>(p >> 16);
            *out++ = static_cast<uint8_t>(p >> 8);
            *out++ = static_cast<uint8_t>(p);
            *out++ = 255;
        }
    return out_.data();
}

}  // namespace face
