// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The faceplate's painting: smooth shapes with shading, the tracker font as single dots, and the wordmark.
// The canvas has flat rectangles and text only; the display still uses it.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "ui/canvas.h"

namespace face::paint {

using pt::ui::Argb;

// `a` to `b`, t = 0 .. 1, alpha too.
inline Argb mix(Argb a, Argb b, float t) {
    t = std::max(0.0f, std::min(1.0f, t));
    Argb out = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        const float x = static_cast<float>((a >> shift) & 0xFF), y = static_cast<float>((b >> shift) & 0xFF);
        out |= static_cast<Argb>(x + (y - x) * t + 0.5f) << shift;
    }
    return out;
}

inline Argb alpha(Argb c, float a) {
    return (c & 0x00FFFFFFu) | (static_cast<Argb>(std::max(0.0f, std::min(1.0f, a)) * 255.0f + 0.5f) << 24);
}

// A picture with an alpha channel, ARGB.
struct Surface {
    int width = 0, height = 0;
    std::vector<uint32_t> px;

    void reset(int w, int h) {
        width = w;
        height = h;
        px.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0u);
    }

    // Src-over.
    void blend(int x, int y, Argb c) {
        if (x < 0 || y < 0 || x >= width || y >= height) return;
        uint32_t& d = px[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
        const uint32_t sa = c >> 24, da = d >> 24;
        if (sa == 0) return;
        if (sa == 255) { d = c; return; }
        const uint32_t rest = da * (255 - sa) / 255, a = sa + rest;
        uint32_t out = a << 24;
        for (int shift = 0; shift < 24; shift += 8)
            out |= ((((c >> shift) & 0xFF) * sa + ((d >> shift) & 0xFF) * rest + a / 2) / a) << shift;
        d = out;
    }
};

// Fills what `inside(x, y)` holds, within the box, with color(x, y); the edges are smooth.
template <class Inside, class Color>
void fill(Surface& s, float x, float y, float w, float h, Inside inside, Color color) {
    constexpr int N = 4;
    const int x1 = static_cast<int>(std::ceil(x + w)), y1 = static_cast<int>(std::ceil(y + h));
    for (int py = static_cast<int>(std::floor(y)); py < y1; ++py)
        for (int px = static_cast<int>(std::floor(x)); px < x1; ++px) {
            const float left = static_cast<float>(px), top = static_cast<float>(py);
            const auto at = [&](float i, float j) { return inside(left + (i + 0.5f) / N, top + (j + 0.5f) / N) ? 1 : 0; };
            // Only a pixel on an edge is sampled finely: its corners and middle disagree.
            const int some = at(0, 0) + at(N - 1, 0) + at(0, N - 1) + at(N - 1, N - 1) + at(1.5f, 1.5f);
            if (!some) continue;
            int hit = N * N;
            if (some < 5) {
                hit = 0;
                for (int j = 0; j < N; ++j)
                    for (int i = 0; i < N; ++i) hit += at(static_cast<float>(i), static_cast<float>(j));
                if (!hit) continue;
            }
            const Argb c = color(static_cast<float>(px) + 0.5f, static_cast<float>(py) + 0.5f);
            s.blend(px, py, alpha(c, static_cast<float>(c >> 24) / 255.0f * static_cast<float>(hit) / (N * N)));
        }
}

// A rectangle with round corners.
struct Round {
    float x, y, w, h, r;
    bool operator()(float px, float py) const {
        if (px < x || py < y || px > x + w || py > y + h) return false;
        const float dx = std::max({x + r - px, 0.0f, px - (x + w - r)});
        const float dy = std::max({y + r - py, 0.0f, py - (y + h - r)});
        return dx * dx + dy * dy <= r * r;
    }
    Round grow(float by) const { return {x - by, y - by, w + 2 * by, h + 2 * by, std::max(0.0f, r + by)}; }
};

struct Oval {
    float cx, cy, rx, ry;
    bool operator()(float px, float py) const {
        const float dx = (px - cx) / rx, dy = (py - cy) / ry;
        return dx * dx + dy * dy <= 1.0f;
    }
    Oval grow(float by) const { return {cx, cy, rx + by, ry + by}; }
};

// Top to bottom.
struct Vertical {
    float y, h;
    Argb top, bottom;
    Argb operator()(float, float py) const { return mix(top, bottom, (py - y) / h); }
};

inline void round(Surface& s, const Round& r, Argb top, Argb bottom) {
    fill(s, r.x, r.y, r.w, r.h, r, Vertical{r.y, r.h, top, bottom});
}
inline void oval(Surface& s, const Oval& o, Argb top, Argb bottom) {
    fill(s, o.cx - o.rx, o.cy - o.ry, 2 * o.rx, 2 * o.ry, o, Vertical{o.cy - o.ry, 2 * o.ry, top, bottom});
}

inline void triangle(Surface& s, float ax, float ay, float bx, float by, float cx, float cy, Argb color) {
    const auto side = [](float px, float py, float x0, float y0, float x1, float y1) {
        return (px - x1) * (y0 - y1) - (x0 - x1) * (py - y1);
    };
    const float x = std::min({ax, bx, cx}), y = std::min({ay, by, cy});
    fill(s, x, y, std::max({ax, bx, cx}) - x, std::max({ay, by, cy}) - y,
         [&](float px, float py) {
             const float u = side(px, py, ax, ay, bx, by), v = side(px, py, bx, by, cx, cy), w = side(px, py, cx, cy, ax, ay);
             return !((u < 0 || v < 0 || w < 0) && (u > 0 || v > 0 || w > 0));
         },
         [color](float, float) { return color; });
}

// The tracker's font draws each font dot as 3 x 3 pixels. These walk its 5-dot-wide dots one by one:
// dot(column, row) from the text's top left, row 5 being below the baseline.
template <class Dot>
void dots(const std::string& text, Dot dot) {
    const pt::ui::BitmapFont& f = *pt::ui::UI_FONT_PT5X5.glyphs;
    int pen = 0;
    for (const char ch : text) {
        const pt::ui::FontGlyph* g = f.find(static_cast<unsigned char>(ch));
        if (!g && ch == '&') {   // the font has none, and a station is named with one
            static const unsigned char AMPERSAND[5] = {0x0C, 0x12, 0x0C, 0x12, 0x0D};
            for (int row = 0; row < 5; ++row)
                for (int col = 0; col < 5; ++col)
                    if (AMPERSAND[row] & (0x10 >> col)) dot(pen + col, row);
        }
        if (g && ch != ' ')
            for (int row = 1; row < g->h; row += 3)
                for (int col = 1; col < g->w; col += 3)
                    if (f.rows[g->offset + row] & (0x8000u >> col))
                        dot(pen + (g->dx + col) / 3, (15 - g->top + row) / 3);
        pen += 6;
    }
}
inline int dots_wide(const std::string& text) { return text.empty() ? 0 : static_cast<int>(text.size()) * 6 - 1; }

// A station_number(): 0, 1 and the dot, 3 x 5 dots a digit and 1 for the dot, so that six characters fit on a
// preset key. dot(column, row) from the top left.
template <class Dot>
void number(const std::string& text, Dot dot) {
    static const char* const ZERO[5] = {"###", "#.#", "#.#", "#.#", "###"};
    static const char* const ONE[5] = {".#.", "##.", ".#.", ".#.", "###"};
    int pen = 0;
    for (const char ch : text) {
        if (ch == '.') {
            dot(pen, 4);
            pen += 2;
            continue;
        }
        for (int row = 0; row < 5; ++row)
            for (int col = 0; col < 3; ++col)
                if ((ch == '1' ? ONE : ZERO)[row][col] == '#') dot(pen + col, row);
        pen += 4;
    }
}
inline int number_wide(const std::string& text) {
    int wide = 0;
    for (const char ch : text) wide += ch == '.' ? 2 : 4;
    return wide ? wide - 1 : 0;
}

// Small lettering on the faceplate: one font dot is `size` pixels.
inline void lettering(Surface& s, const std::string& text, float x, float y, float size, Argb color) {
    dots(text, [&](int c, int r) {
        const Round cell{x + static_cast<float>(c) * size, y + static_cast<float>(r) * size, size, size, 0.0f};
        fill(s, cell.x, cell.y, size, size, cell, [color](float, float) { return color; });
    });
}
inline float lettering_wide(const std::string& text, float size) { return static_cast<float>(dots_wide(text)) * size; }

// "Headgun" in its own pixel letters: slanted, chrome to blue, cut by one dark line. `size` pixels a pixel;
// the picture is about 62 pixels of that size wide and 12 high.
inline void wordmark(Surface& s, float x, float y, float size) {
    static const char* const LETTERS[7][11] = {
        {"##...##", "##...##", "##...##", "##...##", "#######", "##...##", "##...##", "##...##", "##...##", ".......", "......."},
        {".......", ".......", ".#####.", "##...##", "##...##", "#######", "##.....", "##.....", ".######", ".......", "......."},
        {".......", ".......", "######.", ".....##", ".....##", ".######", "##...##", "##...##", ".######", ".......", "......."},
        {".....##", ".....##", ".######", "##...##", "##...##", "##...##", "##...##", "##...##", ".######", ".......", "......."},
        {".......", ".......", ".######", "##...##", "##...##", "##...##", "##...##", ".######", ".....##", ".....##", "######."},
        {".......", ".......", "##...##", "##...##", "##...##", "##...##", "##...##", "##...##", ".######", ".......", "......."},
        {".......", ".......", "######.", "##...##", "##...##", "##...##", "##...##", "##...##", "##...##", ".......", "......."},
    };
    for (int pass = 0; pass < 2; ++pass)
        for (int l = 0; l < 7; ++l)
            for (int row = 0; row < 11; ++row)
                for (int col = 0; col < 7; ++col) {
                    if (LETTERS[l][row][col] != '#') continue;
                    const float left = x + static_cast<float>(l * 8 + col) * size + static_cast<float>(10 - row) * size * 0.3f;
                    const float top = y + static_cast<float>(row) * size;
                    Argb c = row < 5 ? mix(0xFFFFFFFF, 0xFF9FD8FF, static_cast<float>(row) / 4.0f)
                                     : mix(0xFF2FA4FF, 0xFF2450D8, static_cast<float>(row - 5) / 5.0f);
                    if (row == 5) c = 0xFFE8F6FF;
                    const float off = pass ? 0.0f : size * 0.8f;   // the shadow first
                    const Round cell{left + off, top + off, size, size * (pass && row == 4 ? 0.65f : 1.0f), 0.0f};
                    fill(s, cell.x, cell.y, cell.w, cell.h, cell, [&](float, float) { return pass ? c : 0xFF101C50; });
                }
}

}  // namespace face::paint
