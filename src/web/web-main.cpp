// SPDX-License-Identifier: GPL-3.0-or-later
// The browser build: the same radio in a Web Worker. worker.js calls these.
#include <emscripten/emscripten.h>

#include <memory>
#include <string>

#include "../core/radio.h"

namespace {
constexpr int FRAMES = 16 * radio::BLOCK;   // 4096, the page's buffer size
std::unique_ptr<radio::Radio> g_radio;
float g_audio[FRAMES * 2];
std::string g_reply;
}  // namespace

extern "C" {
EMSCRIPTEN_KEEPALIVE int radio_start(unsigned seed, int profile) {
    std::string error;
    const bool known = profile >= 0 && profile < static_cast<int>(radio::profiles().size());
    if (!radio::check_profiles(error)) return 0;
    g_radio = std::make_unique<radio::Radio>(seed, "/", known ? profile : 0);
    return FRAMES;
}
EMSCRIPTEN_KEEPALIVE float* radio_render() {
    g_radio->render(g_audio, FRAMES);
    return g_audio;
}
EMSCRIPTEN_KEEPALIVE const char* radio_state() {
    g_reply = g_radio->state_json();
    return g_reply.c_str();
}
// The built-in names in order, one per line. Usable before radio_start.
EMSCRIPTEN_KEEPALIVE const char* radio_profiles() {
    static std::string names;
    names.clear();
    for (const radio::Profile& p : radio::profiles()) names += p.name + "\n";
    return names.c_str();
}
EMSCRIPTEN_KEEPALIVE void radio_set_profile(int profile) {
    const auto& all = radio::profiles();
    if (!g_radio || profile < 0 || profile >= static_cast<int>(all.size())) return;
    g_radio->command("{\"cmd\":\"set_profile\",\"name\":\"" + all[static_cast<size_t>(profile)].name + "\"}");
}
}

int main() { return 0; }
