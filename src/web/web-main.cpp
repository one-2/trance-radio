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
EMSCRIPTEN_KEEPALIVE int radio_start(unsigned seed) {
    g_radio = std::make_unique<radio::Radio>(seed, "/");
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
}

int main() { return 0; }
