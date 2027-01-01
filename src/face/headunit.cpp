// SPDX-License-Identifier: GPL-3.0-or-later
#include "headunit.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "paint.h"

namespace face {

using pt::ui::Argb;
using pt::ui::Canvas;
using pt::ui::TextSize;

namespace {

constexpr float PI = 3.14159265f;

// The display's colours: a colour dot matrix with blue-white and amber.
constexpr Argb GLASS = 0xFF03050B, UNLIT = 0xFF0C1220, DOT_WHITE = 0xFFE4F2FF, DOT_BLUE = 0xFF4FA8FF,
               DOT_DEEP = 0xFF2457C8, DOT_AMBER = 0xFFFFA51E, DOT_RED = 0xFFFF4A2A, LABEL_DIM = 0xFF26324A;
// The faceplate: gloss black over silver, red lettering, a blue ring.
constexpr Argb SILVER_LIGHT = 0xFFF2F4F7, SILVER_DARK = 0xFF858C98, SEAM = 0xFF1A1D23,
               RED = 0xFFC3132C, LED_ON = 0xFF38C8FF, LED_OFF = 0xFF1B2A3A;

constexpr float PEAK_HOLD = 0.5f;   // seconds

Layout make_layout(bool wide) {
    Layout l{};
    if (!wide) {
        l.width = 360;
        l.height = 420;
        l.display = {14, 42, 332, 198};
        l.buttons[PREV] = {14, 263, 58, 62};
        l.buttons[MUTE] = {75, 255, 80, 78};
        l.buttons[NEXT] = {158, 263, 58, 62};
        l.buttons[BAND] = {219, 263, 52, 62};
        l.buttons[DISP] = {274, 256, 76, 76};
        for (int i = 0; i < PRESETS; ++i) l.buttons[PRESET1 + i] = {13 + i * 56, 350, 54, 56};
    } else {
        l.width = 640;
        l.height = 340;
        l.display = {14, 38, 612, 176};
        l.buttons[PREV] = {22, 225, 76, 52};
        l.buttons[MUTE] = {101, 224, 108, 54};
        l.buttons[NEXT] = {212, 225, 76, 52};
        l.buttons[DISP] = {536, 229, 98, 98};
        l.buttons[BAND] = {296, 225, 58, 52};
        for (int i = 0; i < PRESETS; ++i) l.buttons[PRESET1 + i] = {20 + i * 84, 284, 82, 53};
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

// One lit dot of the matrix, `pitch` apart.
void lamp(Canvas& c, int x, int y, int pitch, Argb color) {
    c.fill_rect(x, y, pitch - 1, pitch - 1, color);
}

// Dot-matrix text: every font dot is its own lamp.
void matrix(Canvas& c, const std::string& text, int x, int y, int pitch, Argb top, Argb bottom) {
    paint::dots(text, [&](int col, int row) {
        lamp(c, x + col * pitch, y + row * pitch, pitch, paint::mix(top, bottom, static_cast<float>(row) / 4.0f));
    });
}

// A shaped silver key: a dark seam, the bevel and the face. `shape` must stay 2 px inside its button's rect.
template <class Shape>
void key(paint::Surface& s, float x, float y, float w, float h, Shape shape, bool down) {
    const auto flat = [](Argb c) { return [c](float, float) { return c; }; };
    // `by` px inside the shape's edge.
    const auto inset = [&shape](float by) {
        return [&shape, by](float px, float py) {
            return shape(px - by, py) && shape(px + by, py) && shape(px, py - by) && shape(px, py + by);
        };
    };
    // The seam: the shape itself. Inside it the bevel, and the face inside that.
    paint::fill(s, x, y, w, h, shape, flat(SEAM));
    paint::fill(s, x, y, w, h, inset(1.5f),
                paint::Vertical{y, h, down ? SILVER_DARK : SILVER_LIGHT, down ? SILVER_LIGHT : SILVER_DARK});
    paint::fill(s, x, y, w, h, inset(4.0f),
                paint::Vertical{y, h, down ? 0xFF8D949F : 0xFFE6E9EE, down ? 0xFFB4BAC3 : 0xFFABB1BB});
}

}  // namespace

std::string station_number(int station) {
    std::string out;
    for (int bit = 0; bit < 4 || (station >> bit) != 0; ++bit) {
        if (bit == 2) out.insert(out.begin(), '.');
        out.insert(out.begin(), (station >> bit) & 1 ? '1' : '0');
    }
    return out;
}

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
        // A full-scale sine is SAMPLES / 4 under this window. The floor is 60 dB under it, the top 12 dB.
        const float db = 20.0f * std::log10(most / (SAMPLES / 4.0f) + 1e-9f);
        const float v = std::max(0.0f, std::min(1.0f, (db + 60.0f) / 48.0f));

        bars_[b] = std::max(v, bars_[b] - 1.8f * dt);   // up at once, down slowly
        if (bars_[b] >= peaks_[b]) {
            peaks_[b] = bars_[b];
            held_[b] = 0.0f;
        } else if ((held_[b] += dt) > PEAK_HOLD) {
            peaks_[b] = std::max(bars_[b], peaks_[b] - 0.7f * dt);
        }
    }
}

// Everything but the display. It changes with the buttons' state only, so draw() keeps it.
void HeadUnit::draw_faceplate(const State& s, bool wide) {
    using paint::Oval;
    using paint::Round;
    using paint::Vertical;
    const Layout& l = layout(wide);
    paint::Surface& f = plate_;
    f.reset(l.width, l.height);
    const float W = static_cast<float>(l.width), H = static_cast<float>(l.height);
    const auto flat = [](Argb c) { return [c](float, float) { return c; }; };
    const auto text = [&](const std::string& label, float cx, float y, float size, Argb color) {
        paint::lettering(f, label, std::floor(cx - paint::lettering_wide(label, size) / 2), y, size, color);
    };

    // The body: a chrome rim, gloss black above, brushed silver below. Its top edge is where the monkey sits.
    const Round body{0, 0, W, H, 18};
    paint::round(f, body, SILVER_LIGHT, SILVER_DARK);
    const Round inner = body.grow(-3);
    const float split = static_cast<float>(l.display.y + l.display.h + 9);
    paint::fill(f, inner.x, inner.y, inner.w, inner.h, inner, [&](float, float y) {
        if (y < split) return paint::mix(0xFF1D2028, 0xFF050608, y / 60.0f);
        if (y < split + 2) return Argb{0xFFFFFFFF};
        // Brushed: each row a little lighter or darker.
        const uint32_t row = static_cast<uint32_t>(y) * 2654435761u;
        const Argb base = paint::mix(0xFFD5D9DF, 0xFF8F959F, (y - split) / (H - split));
        return paint::mix(base, (row & 0x100) ? 0xFFFFFFFF : 0xFF50555E, static_cast<float>(row >> 28) / 110.0f);
    });

    // The wordmark, and the lamps beside it.
    paint::wordmark(f, 14, wide ? 5.0f : 8.0f, wide ? 2.6f : 2.5f);
    const char* const lamps[3] = {"PWR", "ST", "GEN"};
    const bool lit[3] = {true, true, s.seed != 0};
    for (int i = 0; i < 3; ++i) {
        const float x = W - 118 + static_cast<float>(i) * 36, y = wide ? 13.0f : 15.0f;
        if (lit[i]) paint::oval(f, Oval{x + 12, y, 7, 7}, paint::alpha(LED_ON, 0.3f), paint::alpha(LED_ON, 0.3f));
        paint::oval(f, Oval{x + 12, y, 3.5f, 3.5f}, lit[i] ? 0xFFD8F6FF : LED_OFF, lit[i] ? LED_ON : LED_OFF);
        text(lamps[i], x + 12, y + 8, 1.5f, lit[i] ? 0xFFDDE6F2 : 0xFF5C6678);
    }

    // The display's frame.
    const Rect& d = l.display;
    const Round frame{static_cast<float>(d.x - 5), static_cast<float>(d.y - 4), static_cast<float>(d.w + 10),
                      static_cast<float>(d.h + 8), 16};
    paint::round(f, frame, 0xFF05060A, 0xFF565D6C);
    paint::round(f, frame.grow(-2), 0xFF000000, 0xFF0A0C12);

    // The oval clusters that the keys lie in.
    const auto cluster = [&](const Round& r) {
        paint::round(f, r.grow(2), 0xFF6B717C, 0xFFF4F6F9);
        paint::round(f, r, 0xFF3A3F49, 0xFF777E8A);
    };
    const Rect &prev = l.buttons[PREV], &mute = l.buttons[MUTE], &next = l.buttons[NEXT], &disp = l.buttons[DISP];
    const Rect &first = l.buttons[PRESET1], &last = l.buttons[PRESET1 + PRESETS - 1];
    cluster({static_cast<float>(prev.x - 6), static_cast<float>(mute.y), static_cast<float>(next.x + next.w - prev.x + 12),
             static_cast<float>(mute.h), static_cast<float>(mute.h) / 2});
    const Round bar{static_cast<float>(first.x - 6), static_cast<float>(first.y - 1),
                    static_cast<float>(last.x + last.w - first.x + 12), static_cast<float>(first.h + 2),
                    static_cast<float>(first.h) / 2};
    cluster(bar);

    const auto down = [&](int b) { return ((s.pressed >> b) & 1u) != 0; };

    // Previous and next: they curve round the mute key.
    const Oval around{mute.x + mute.w / 2.0f, mute.y + mute.h / 2.0f, mute.w / 2.0f + 2, mute.h / 2.0f + 2};
    for (const int b : {PREV, NEXT}) {
        const Rect& r = l.buttons[b];
        const float x = static_cast<float>(r.x), y = static_cast<float>(r.y), w = static_cast<float>(r.w),
                    h = static_cast<float>(r.h);
        const Round pill{x + 2, y + 4, w - 4, h - 8, h / 2 - 4};
        key(f, x, y, w, h, [&](float px, float py) { return pill(px, py) && !around(px, py); }, down(b));
        const float dir = b == PREV ? -1.0f : 1.0f, cy = y + h / 2 + (down(b) ? 2.0f : 0.0f);
        const float cx = x + w / 2 + dir * 4;
        for (const float at : {-7.0f, 7.0f})
            paint::triangle(f, cx + at - dir * 7, cy - 9, cx + at - dir * 7, cy + 9, cx + at + dir * 7, cy, RED);
    }

    // Mute, in a red ring: a speaker with a cross, lit while muted.
    {
        const float cx = around.cx, cy = around.cy;
        const Oval disc{cx, cy, mute.w / 2.0f - 4, mute.h / 2.0f - 2};
        paint::oval(f, disc.grow(2), SEAM, SEAM);
        paint::oval(f, disc, down(MUTE) ? SILVER_DARK : SILVER_LIGHT, down(MUTE) ? SILVER_LIGHT : SILVER_DARK);
        const Oval ring = disc.grow(-4);
        paint::oval(f, ring, 0xFFE8354A, 0xFF8E0A1E);
        const Argb top = s.muted ? 0xFFFF6A52 : 0xFFF0F2F5, bottom = s.muted ? 0xFFD01530 : 0xFFA9AFB9;
        paint::oval(f, ring.grow(-3), down(MUTE) ? paint::mix(top, SEAM, 0.3f) : top,
                    down(MUTE) ? paint::mix(bottom, 0xFFFFFFFF, 0.2f) : bottom);
        const Argb ink = s.muted ? 0xFFFFFFFF : RED;
        const float y = cy - (wide ? 17.0f : 20.0f) + (down(MUTE) ? 2.0f : 0.0f);
        // The speaker: its box and its cone.
        paint::fill(f, cx - 13, y, 12, 16,
                    [&](float px, float py) {
                        const float out = std::max(0.0f, px - (cx - 8));
                        return px >= cx - 13 && px <= cx - 1 && std::abs(py - y - 8) <= 4 + out * 0.6f;
                    },
                    flat(ink));
        paint::fill(f, cx + 2, y + 2, 12, 12,
                    [&](float px, float py) {
                        const float dx = px - (cx + 8), dy = py - (y + 8);
                        return std::abs(dx) <= 5 && std::abs(dy) <= 5 &&
                               std::min(std::abs(dx - dy), std::abs(dx + dy)) <= 2.0f;
                    },
                    flat(ink));
        text("MUTE", cx, y + 21, 2, ink);
    }

    // BAND: the next bank of stations.
    {
        const Rect& r = l.buttons[BAND];
        const float x = static_cast<float>(r.x), y = static_cast<float>(r.y), w = static_cast<float>(r.w),
                    h = static_cast<float>(r.h);
        const Round pill{x + 2, y + 4, w - 4, h - 8, 12};
        key(f, x, y, w, h, pill, down(BAND));
        text("BAND", x + w / 2, y + h / 2 - 4 + (down(BAND) ? 2.0f : 0.0f), 1.5f, RED);
    }

    // The preset keys: pieces of one long oval.
    for (int i = 0; i < PRESETS; ++i) {
        const Rect& r = l.buttons[PRESET1 + i];
        const float x = static_cast<float>(r.x), y = static_cast<float>(r.y), w = static_cast<float>(r.w),
                    h = static_cast<float>(r.h);
        const Round own{x + 1, y + 2, w - 2, h - 4, 11}, within = bar.grow(-3);
        const int station = s.bank * PRESETS + i;
        const bool chosen = station == s.preset, held = down(PRESET1 + i), none = station >= s.stations;
        key(f, x, y, w, h, [&](float px, float py) { return own(px, py) && within(px, py); }, held);
        const float cx = x + w / 2, sink = held ? 2.0f : 0.0f;
        // The number of the station that the key picks. Whole pixels for each dot, so that it stays sharp.
        const std::string number = station_number(station + 1);
        const float across = wide ? 3.0f : 2.0f;
        const float left = std::floor(cx - static_cast<float>(paint::number_wide(number)) * across / 2);
        const Argb ink = chosen ? 0xFFE0102C : none ? 0xFF8D939E : 0xFF4A1420;
        paint::number(number, [&](int c, int row) {
            paint::round(f, {left + static_cast<float>(c) * across, y + 13 + sink + static_cast<float>(row) * 3, across, 3, 0},
                         ink, ink);
        });
        const Round led{cx - 12, y + h - 16 + sink, 24, 6, 3};
        if (chosen) paint::round(f, led.grow(2), paint::alpha(LED_ON, 0.45f), paint::alpha(LED_ON, 0.45f));
        paint::round(f, led, chosen ? 0xFFD8F6FF : 0xFF2A3038, chosen ? LED_ON : 0xFF565D68);
    }

    // The knob: a button (DISP) in a blue light ring, with a turned cap.
    {
        const bool held = down(DISP);
        const float cx = disp.x + disp.w / 2.0f, cy = disp.y + disp.h / 2.0f, R = disp.w / 2.0f;
        const Oval rim{cx, cy, R, R};
        paint::oval(f, rim, 0xFF5D6470, 0xFFF4F6F9);
        paint::oval(f, rim.grow(-2), SEAM, SEAM);
        paint::fill(f, cx - R, cy - R, 2 * R, 2 * R, rim.grow(-3), [&](float px, float py) {
            const float from = std::abs(std::hypot(px - cx, py - cy) - (R - 8));
            const Argb glow = paint::mix(held ? 0xFF6FD8FF : 0xFF1E8CFF, 0xFF06163A, from / 5.5f);
            return from < 1.5f ? paint::mix(glow, 0xFFFFFFFF, held ? 0.7f : 0.4f) : glow;
        });
        const float cap = R - (held ? 15.0f : 13.0f);
        paint::oval(f, {cx, cy, cap + 2, cap + 2}, SEAM, SEAM);
        paint::fill(f, cx - cap, cy - cap, 2 * cap, 2 * cap, Oval{cx, cy, cap, cap}, [&](float px, float py) {
            // Turned metal: two bright and two dark fans, and a knurled edge.
            const float a = std::atan2(py - cy, px - cx), r = std::hypot(px - cx, py - cy);
            Argb c = paint::mix(0xFF7E8591, 0xFFF4F6FA, 0.5f + 0.5f * std::cos(2 * a + PI / 2));
            if (r > cap - 4) c = paint::mix(c, std::sin(a * 36) > 0 ? 0xFFFFFFFF : 0xFF3C424D, 0.5f);
            else if (r > cap - 6) c = paint::mix(c, 0xFF3C424D, 0.5f);
            return held ? paint::mix(c, 0xFF20242C, 0.18f) : c;
        });
        text("DISP", cx, cy - (wide ? 5 : 4) + (held ? 1.0f : 0.0f), wide ? 2.0f : 1.5f, SEAM);
    }

    // A small blue LCD, where the wide unit has room.
    if (wide) {
        const Round lcd{362, 232, 166, 40, 8};
        paint::round(f, lcd.grow(3), SEAM, 0xFFE8EBEF);
        paint::round(f, lcd, 0xFF0A1FB0, 0xFF2A55F0);
        // The station's number and what the radio does, centred together.
        const std::string number = station_number(s.preset + 1), line = s.muted ? "MUTE" : "ON AIR";
        const float digits = static_cast<float>(paint::number_wide(number)) * 2;
        const float x = std::floor(lcd.x + (lcd.w - digits - 10 - paint::lettering_wide(line, 2.5f)) / 2);
        paint::number(number, [&](int c, int r) {
            paint::round(f, {x + static_cast<float>(c) * 2, lcd.y + 12.0f + static_cast<float>(r) * 3, 2, 3, 0},
                         0xFFD6E4FF, 0xFFD6E4FF);
        });
        paint::lettering(f, line, x + digits + 10, lcd.y + 13, 2.5f, 0xFFD6E4FF);
    }

    // The gloss: a slanted sheen over the black half.
    paint::fill(f, inner.x, inner.y, inner.w, split - inner.y,
                [&](float x, float y) { return inner(x, y) && y < split && x + y * 2.2f > W * 0.62f && x + y * 2.2f < W * 0.80f; },
                flat(0x12FFFFFF));
}

void HeadUnit::draw_bars(const Rect& r) {
    const int step = r.w / BANDS, w = step - 2, left = r.x + (r.w - step * BANDS + 2) / 2;
    constexpr int CELL = 4;   // 3 px lit, 1 dark
    const int cells = r.h / CELL;
    for (int b = 0; b < BANDS; ++b) {
        const int x = left + b * step;
        const int lit = static_cast<int>(bars_[b] * static_cast<float>(cells) + 0.5f);
        for (int i = 0; i < cells; ++i) {
            // Blue below, amber above.
            const Argb on = i >= cells * 7 / 8 ? DOT_RED : i >= cells / 2 ? DOT_AMBER
                            : paint::mix(DOT_DEEP, DOT_WHITE, static_cast<float>(i) / (static_cast<float>(cells) / 2));
            canvas_.fill_rect(x, r.y + r.h - (i + 1) * CELL, w, CELL - 1, i < lit ? on : UNLIT);
        }
        const int peak = static_cast<int>(peaks_[b] * static_cast<float>(cells) + 0.5f);
        if (peak > 0) canvas_.fill_rect(x, r.y + r.h - peak * CELL, w, CELL - 1, DOT_WHITE);
    }
}

void HeadUnit::draw_scope(const Rect& r, const float* samples) {
    const int middle = r.y + r.h / 2;
    for (int x = 0; x < r.w; x += 6) canvas_.fill_rect(r.x + x, middle, 2, 1, LABEL_DIM);
    constexpr int DOT = 4, WINDOW = SAMPLES / 2;
    // Starts where the wave goes up through zero, so a steady tone stands still.
    int start = 0;
    for (int i = 1; samples && i < SAMPLES - WINDOW; ++i)
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f) { start = i; break; }
    int before = middle;
    for (int x = 0; x + DOT <= r.w; x += DOT) {
        const float v = samples ? finite(samples[start + x * WINDOW / r.w] * 3.0f) : 0.0f;
        const int y = middle - static_cast<int>(v * static_cast<float>(r.h / 2 - DOT));
        const int top = x ? std::min(before, y) : y, bottom = x ? std::max(before, y) : y;
        for (int at = top / DOT * DOT; at <= bottom; at += DOT) {
            const float far = std::abs(static_cast<float>(at - middle)) / static_cast<float>(r.h / 2);
            lamp(canvas_, r.x + x, at, DOT, paint::mix(DOT_WHITE, DOT_AMBER, far * 1.6f));
        }
        before = y;
    }
}

// Frames fly out of the middle: faster with the bass, brighter on the beat.
void HeadUnit::draw_tunnel(const Rect& r, const State& s, float dt) {
    const Canvas::ClipScope inside(canvas_, r.x, r.y, r.w, r.h);
    const float bass = (bars_[0] + bars_[1] + bars_[2] + bars_[3]) / 4.0f;
    const float beat = s.muted ? 0.0f : 1.0f - s.opening;
    travel_ = std::fmod(travel_ + dt * (s.muted ? 0.05f : 0.25f + bass), 1.0f);
    const int cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    constexpr int FRAMES = 7;
    const Argb colors[3] = {DOT_BLUE, DOT_AMBER, DOT_WHITE};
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
        canvas_.fill_rect(x - 3, y - 3, 6, 6, DOT_WHITE);
    }
}

void HeadUnit::draw_display(const State& s, const float* samples, const Rect& r, double seconds, float dt, bool wide) {
    const Canvas::ClipScope inside(canvas_, r.x, r.y, r.w, r.h);
    canvas_.fill_rect(r.x, r.y, r.w, r.h, GLASS);
    for (int y = r.y + 2; y < r.y + r.h; y += 4)
        for (int x = r.x + 2; x < r.x + r.w; x += 4) canvas_.fill_rect(x, y, 2, 2, 0xFF080C16);

    // The source label at the left, behind a curve: the preset and a note that hops on the beat.
    const int pane = wide ? 84 : 66;
    const int top = wide ? 82 : 96;   // the height of the label and the text; the analyzer is under it
    // The station's number; dim while the keys show another bank.
    const bool here = s.preset / PRESETS == s.bank;
    const int pitch = wide ? 5 : 4;   // of the note under the number
    const int across = wide ? 3 : 2, down = wide ? 5 : 4;   // one dot of the number
    paint::number(station_number(s.preset + 1), [&](int col, int row) {
        const Argb color = here ? paint::mix(DOT_WHITE, DOT_BLUE, static_cast<float>(row) / 4.0f) : DOT_DEEP;
        canvas_.fill_rect(r.x + 8 + col * across, r.y + 10 + row * down, across, down - 1, color);
    });
    const int hop = !s.muted && s.opening < 0.5f ? 3 : 0;
    static const char* const NOTE[6] = {"..##.", "..#.#", "..#..", "..#..", "###..", "###.."};
    for (int row = 0; row < 6; ++row)
        for (int col = 0; col < 5; ++col)
            if (NOTE[row][col] == '#')
                lamp(canvas_, r.x + 8 + pitch * (col + 3), r.y + 16 + pitch * (row + 6) - hop, pitch, DOT_BLUE);
    for (int y = 0; y < top; y += 4) {
        const float t = static_cast<float>(y) / static_cast<float>(top) * 2.0f - 1.0f;
        lamp(canvas_, r.x + pane - 2 - static_cast<int>(t * t * 10.0f), r.y + y + 2, 4, DOT_DEEP);
    }

    const int left = r.x + pane + 8, right = r.x + r.w - 10, room = right - left;

    // The indicators.
    const bool known = !s.tuning && !s.section.empty();
    const char* const marks[3] = {"MUTE", "TUNE", "BEAT"};
    const bool on[3] = {s.muted, s.tuning || s.section.empty(), !s.muted && s.opening < 0.4f};
    for (int i = 0; i < 3; ++i)
        canvas_.text(marks[i], left + i * 60, r.y + 6, on[i] ? DOT_AMBER : LABEL_DIM, TextSize::SMALL);
    canvas_.text("BANK " + std::to_string(s.bank + 1), left + 180, r.y + 6, DOT_AMBER, TextSize::SMALL);
    const char* const looks[MODES] = {"SPEC", "WAVE", "TUNL"};
    if (wide) text_right(canvas_, looks[s.mode % MODES], right, r.y + 6, DOT_BLUE, TextSize::SMALL);

    // The station, large. A name too long for its field scrolls: it stands, runs out and comes round.
    if (s.station != scrollStation_) {
        scrollStation_ = s.station;
        scrollFrom_ = seconds;
    }
    std::string name = s.station;   // capitals: the font's small letters are hard to read this large
    for (char& c : name)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    const int dots = paint::dots_wide(name), least = wide ? 5 : 4;
    int big = wide ? 7 : 6;
    while (big > least && dots * big > room) --big;
    if (dots * big > room) big = wide ? 6 : 5;   // it scrolls, so it may as well be large
    const int nameY = r.y + 19;
    const int width = dots * big;
    {
        const Canvas::ClipScope field(canvas_, left, nameY, room, big * 6);
        if (width <= room) {
            matrix(canvas_, name, left, nameY, big, DOT_WHITE, DOT_BLUE);
        } else {
            const int loop = width + big * 12;
            const double run = std::max(0.0, std::fmod(seconds - scrollFrom_, 1.5 + loop / 60.0) - 1.5);
            const int gone = static_cast<int>(run * 60.0) / big * big;   // a dot at a time, as a matrix does
            matrix(canvas_, name, left - gone, nameY, big, DOT_WHITE, DOT_BLUE);
            matrix(canvas_, name, left - gone + loop, nameY, big, DOT_WHITE, DOT_BLUE);
        }
    }

    // Tempo, key and where the song is.
    std::string key = s.key.empty() ? "--" : s.key;
    const size_t harmonic = key.find("harmonic-minor");
    if (harmonic != std::string::npos) key.replace(harmonic, std::string::npos, "harm min");
    std::string section = s.tuning ? "TUNING" : s.section.empty() ? "LOADING" : s.section;
    if (known) section += " " + std::to_string(s.unit) + "/" + std::to_string(s.units);
    const std::string bpm = s.bpm > 0 ? std::to_string(s.bpm) + " BPM" : "--- BPM";
    const std::string bar = s.muted ? "MUTE" : known ? "BAR " + std::to_string(s.bar) + "/8" : "BAR -/8";
    if (wide) {
        const int y = r.y + 63;
        canvas_.text(bpm, left, y, DOT_AMBER, TextSize::SMALL);
        canvas_.text(key, left + 96, y, DOT_AMBER, TextSize::SMALL);
        canvas_.text(section, left + 252, y, DOT_BLUE, TextSize::SMALL);
        text_right(canvas_, bar, right, y, DOT_BLUE, TextSize::SMALL);
    } else {
        canvas_.text(bpm, left, r.y + 58, DOT_AMBER, TextSize::SMALL);
        text_right(canvas_, key, right, r.y + 58, DOT_AMBER, TextSize::SMALL);
        canvas_.text(section, left, r.y + 76, DOT_BLUE, TextSize::SMALL);
        text_right(canvas_, bar, right, r.y + 76, DOT_BLUE, TextSize::SMALL);
    }

    const int foot = s.seed ? 16 : 4;
    const Rect picture = {r.x + 8, r.y + top, r.w - 16, r.h - top - foot - 2};
    if (s.mode == 1) draw_scope(picture, s.muted ? nullptr : samples);
    else if (s.mode == 2) draw_tunnel(picture, s, dt);
    else draw_bars(picture);

    if (s.seed) {
        canvas_.text("SEED " + std::to_string(s.seed), r.x + 10, r.y + r.h - 13, 0xFF54688C, TextSize::SMALL);
        if (!wide) text_right(canvas_, looks[s.mode % MODES], r.x + r.w - 10, r.y + r.h - 13, DOT_BLUE, TextSize::SMALL);
    }
}

const uint8_t* HeadUnit::draw(const State& state, const float* samples, double seconds, bool wide) {
    const Layout& l = layout(wide);
    const float dt = last_ < 0 ? 1.0f / 60 : static_cast<float>(std::max(0.0, std::min(0.1, seconds - last_)));
    last_ = seconds;
    analyze(state.muted ? nullptr : samples, dt);

    // The faceplate anew only when something on it changed.
    const uint32_t shows = (state.pressed & 0x7FFu) | static_cast<uint32_t>(state.preset & 31) << 11 |
                           static_cast<uint32_t>(state.bank & 7) << 16 | (state.muted ? 1u << 19 : 0u) |
                           (state.seed ? 1u << 20 : 0u) | (wide ? 1u << 21 : 0u) |
                           static_cast<uint32_t>(state.stations & 31) << 22;
    if (shows != plateShows_) {
        plateShows_ = shows;
        draw_faceplate(state, wide);
    }
    const Rect& d = l.display;
    draw_display(state, samples, d, seconds, dt, wide);

    out_.resize(static_cast<size_t>(l.width) * static_cast<size_t>(l.height) * 4);
    const uint32_t* px = canvas_.pixels();
    const paint::Round glass{static_cast<float>(d.x), static_cast<float>(d.y), static_cast<float>(d.w),
                             static_cast<float>(d.h), 12};
    uint8_t* out = out_.data();
    for (int y = 0; y < l.height; ++y)
        for (int x = 0; x < l.width; ++x) {
            uint32_t p = plate_.px[static_cast<size_t>(y * l.width + x)];
            // A pixel is solid or clear: Android reads the colours as premultiplied, the web page does not.
            p = (p >> 24) >= 128 ? p | 0xFF000000u : 0u;
            if (x >= d.x && x < d.x + d.w && y >= d.y && y < d.y + d.h &&
                glass(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f))
                p = px[y * pt::ui::DESIGN_W + x];
            *out++ = static_cast<uint8_t>(p >> 16);
            *out++ = static_cast<uint8_t>(p >> 8);
            *out++ = static_cast<uint8_t>(p);
            *out++ = static_cast<uint8_t>(p >> 24);
        }
    return out_.data();
}

}  // namespace face
