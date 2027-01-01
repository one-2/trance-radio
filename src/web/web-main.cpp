// SPDX-License-Identifier: GPL-3.0-or-later
// The browser build: the same radio in a Web Worker. worker.js calls these.
#include <emscripten/emscripten.h>

#include <memory>
#include <string>

#include "../core/beat.h"
#include "../core/radio.h"

namespace {
constexpr int FRAMES = 16 * radio::BLOCK;   // 4096, the page's buffer size
std::unique_ptr<radio::Radio> g_radio;
float g_audio[FRAMES * 2];
std::string g_reply;
radio::BeatClock g_clock;
int64_t g_rendered = 0;
int g_beats[1 + 8];   // how many beats began in the last buffer, then the frame of each
}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE int radio_start(unsigned seed, int profile) {
    std::string error;
    const bool known = profile >= 0 && profile < static_cast<int>(radio::profiles().size());
    if (!radio::check_profiles(error)) return 0;
    g_radio = std::make_unique<radio::Radio>(seed, "/", known ? profile : 0);
    g_clock = radio::BeatClock();
    g_rendered = 0;
    return FRAMES;
}
EMSCRIPTEN_KEEPALIVE float* radio_render() {
    g_beats[0] = 0;
    for (int done = 0; done < FRAMES; done += radio::BLOCK) {
        g_radio->render(g_audio + done * 2, radio::BLOCK);
        if (g_clock.add(g_rendered, radio::BLOCK, g_radio->step(), g_radio->bpm()) && g_beats[0] < 8)
            g_beats[++g_beats[0]] = done + radio::BLOCK / 2;
        g_rendered += radio::BLOCK;
    }
    return g_audio;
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
    for (const radio::Profile& p : radio::profiles()) names += p.name + "\t" + radio::station_title(p.name) + "\n";
    return names.c_str();
}
EMSCRIPTEN_KEEPALIVE void radio_set_profile(int profile) {
    const auto& all = radio::profiles();
    if (!g_radio || profile < 0 || profile >= static_cast<int>(all.size())) return;
    g_radio->command("{\"cmd\":\"set_profile\",\"name\":\"" + all[static_cast<size_t>(profile)].name + "\"}");
}
}

int main() { return 0; }
