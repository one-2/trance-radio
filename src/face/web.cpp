// SPDX-License-Identifier: GPL-3.0-or-later
// The head unit for the web page: a second, small WebAssembly program that runs on the page itself, so a
// button shows at once. web/page.js calls these.
#include <emscripten/emscripten.h>

#include "../core/beat.h"
#include "../gen/profile.h"
#include "headunit.h"

namespace {
face::HeadUnit g_unit;
float g_samples[face::SAMPLES];
int g_layout[2 + 4 * face::BUTTONS];

const radio::Profile* station_profile(int station) {
    const auto& all = radio::profiles();
    const int at = station + radio::FIRST_STATION;
    return station >= 0 && at < static_cast<int>(all.size()) ? &all[static_cast<size_t>(at)] : nullptr;
}
}  // namespace

extern "C" {
// Width, height, then x, y, w, h of each button in face::Button's order.
EMSCRIPTEN_KEEPALIVE const int* face_layout(int wide) {
    const face::Layout& l = face::layout(wide);
    g_layout[0] = l.width;
    g_layout[1] = l.height;
    for (int i = 0; i < face::BUTTONS; ++i) {
        const face::Rect& r = l.buttons[i];
        const int v[4] = {r.x, r.y, r.w, r.h};
        for (int k = 0; k < 4; ++k) g_layout[2 + i * 4 + k] = v[k];
    }
    return g_layout;
}
// face::SAMPLES mono values that the next face_draw() reads.
EMSCRIPTEN_KEEPALIVE float* face_samples() { return g_samples; }
EMSCRIPTEN_KEEPALIVE const uint8_t* face_draw(const char* station, const char* key, const char* section, int preset,
                                              int bpm, int bar, int unit, int units, unsigned seed, int playing,
                                              int tuning, int mode, unsigned pressed, float opening, double seconds,
                                              int wide, int bank, int stations) {
    const face::State s{station, key,  section,      preset,       bpm,  bar,     unit,   units,
                        seed,    playing != 0, tuning != 0, mode, pressed, opening, bank, stations};
    return g_unit.draw(s, g_samples, seconds, wide != 0);
}
// Where a station's originals are, and what the link says. "" = none.
EMSCRIPTEN_KEEPALIVE const char* face_link(int station) {
    const radio::Profile* p = station_profile(station);
    return p ? p->link.c_str() : "";
}
EMSCRIPTEN_KEEPALIVE const char* face_link_text(int station) {
    const radio::Profile* p = station_profile(station);
    return p ? p->linkText.c_str() : "";
}
}

int main() { return 0; }
