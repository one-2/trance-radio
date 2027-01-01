// SPDX-License-Identifier: GPL-3.0-or-later
// The browser build: the same radio in a Web Worker. worker.js calls these.
#include <emscripten/emscripten.h>

#include <memory>
#include <string>
#include <vector>

#include "../core/beat.h"
#include "../core/radio.h"
#include "screen.h"

namespace {
constexpr int FRAMES = 16 * radio::BLOCK;   // 4096, player.js's buffer size
std::unique_ptr<radio::Radio> g_radio;
float g_audio[FRAMES * 2];
std::string g_reply;
radio::BeatClock g_clock;
int64_t g_rendered = 0;
int g_beats[1 + 8];   // how many cymbal hits began in the last buffer, then the frame of each

// The tracker page's pictures: one for each half of a buffer (23 a second), as RGBA for a canvas.
constexpr int SCREENS = 2;
constexpr int PIXELS = pt::ui::DESIGN_W * pt::ui::DESIGN_H;
std::unique_ptr<radio::TrackerScreen> g_screen;
std::vector<uint32_t> g_pictures;

void draw_screen(int at) {
    const uint32_t* argb = g_screen->draw(*g_radio, g_rendered * 1000 / radio::RATE);
    uint32_t* out = g_pictures.data() + at * PIXELS;
    for (int i = 0; i < PIXELS; ++i) {
        const uint32_t p = argb[i];   // canvas bytes are R, G, B, A
        out[i] = 0xFF000000u | (p & 0x0000FF00u) | ((p >> 16) & 0xFFu) | ((p & 0xFFu) << 16);
    }
}
}  // namespace

extern "C" {
// `since` is the seconds since the page loaded: the station is that far past its start point.
EMSCRIPTEN_KEEPALIVE int radio_start(unsigned seed, int station, double since) {
    std::string error;
    const int profile = station + radio::FIRST_STATION;
    const bool known = station >= 0 && profile < static_cast<int>(radio::profiles().size());
    if (!radio::check_profiles(error)) return 0;
    g_screen.reset();
    const int tuned = known ? profile : radio::FIRST_STATION;
    const int64_t at = radio::station_start(seed, tuned) + static_cast<int64_t>(since * radio::RATE);
    g_radio = std::make_unique<radio::Radio>(seed, "/", tuned, at);
    g_clock = radio::BeatClock();
    g_rendered = 0;
    return FRAMES;
}
EMSCRIPTEN_KEEPALIVE float* radio_render(int pictures) {
    g_beats[0] = 0;
    for (int done = 0; done < FRAMES; done += radio::BLOCK) {
        g_radio->render(g_audio + done * 2, radio::BLOCK);
        if (g_clock.add(g_rendered, radio::BLOCK, g_radio->step(), g_radio->hit(), g_radio->bpm()) && g_beats[0] < 8)
            g_beats[++g_beats[0]] = done + radio::BLOCK / 2;
        g_rendered += radio::BLOCK;
        const int end = done + radio::BLOCK;
        if (g_screen && pictures && end % (FRAMES / SCREENS) == 0) draw_screen(end / (FRAMES / SCREENS) - 1);
    }
    return g_audio;
}
// After radio_start: radio_render(1) also draws the tracker screen. Returns the first of the two pictures.
EMSCRIPTEN_KEEPALIVE const uint32_t* radio_screen() {
    g_screen = std::make_unique<radio::TrackerScreen>();
    g_pictures.assign(static_cast<size_t>(SCREENS) * PIXELS, 0);
    return g_pictures.data();
}
EMSCRIPTEN_KEEPALIVE const int* radio_beats() { return g_beats; }
EMSCRIPTEN_KEEPALIVE const char* radio_state() {
    g_reply = g_radio->state_json();
    return g_reply.c_str();
}
// The built-in stations in order, one per line: name, a tab, the title. Usable before radio_start.
EMSCRIPTEN_KEEPALIVE const char* radio_profiles() {
    static std::string names;
    names.clear();
    const auto& all = radio::profiles();
    for (size_t i = radio::FIRST_STATION; i < all.size(); ++i)
        names += all[i].name + "\t" + radio::station_title(all[i].name) + "\n";
    return names.c_str();
}
}

int main() { return 0; }
