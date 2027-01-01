// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The radio as a car head unit: faceplate, buttons and display. The display is drawn with the tracker's canvas,
// all lettering but the wordmark with its font, and the faceplate's shapes with paint.h.
// The web page and the Android app show this picture. No engine and no input: the caller passes the
// radio's state and the audio that is heard, and puts its own buttons over layout()'s rectangles.
// The monkey is not in the picture: it sits on the top edge, drawn by the caller.
// Outside the rounded corners the picture is clear (alpha 0).
#include <cstdint>
#include <string>
#include <vector>

#include "paint.h"
#include "ui/canvas.h"

namespace face {

constexpr int RATE     = 48000;
constexpr int SAMPLES  = 2048;   // mono frames of audio for one picture, the newest last
constexpr int PRESETS  = 6;      // preset keys; the stations come in banks of this many, like a car radio
constexpr int MODES    = 3;      // DISP: spectrum bars, scope, tunnel
constexpr int BANDS    = 24;

enum Button { PREV, MUTE, NEXT, DISP, BAND, PRESET1, BUTTONS = PRESET1 + PRESETS };

struct Rect {
    int x, y, w, h;
};

// In picture pixels. DISP is the knob. One picture pixel is at least 0.85 screen units where the caller can help it, so the
// smallest button side (52) stays 44 or more.
struct Layout {
    int width, height;
    Rect display;
    Rect buttons[BUTTONS];
};
const Layout& layout(bool wide);   // wide: a desktop window; else a phone held upright

// A station's number (1-based) as the unit shows it: binary like a tuner's frequency, at least four digits,
// two of them after the dot. 6 is "01.10", 16 is "100.00".
std::string station_number(int station);

struct State {
    std::string station;          // title
    std::string key, section;     // "" = not known yet
    int preset = 0;               // the station tuned, 0 .. stations - 1
    int bpm = 0;                  // 0 = not known yet
    int bar = 0, unit = 0, units = 0;
    uint32_t seed = 0;            // 0 = none yet
    bool muted = true;            // the radio is always on; muted, the analyzer gets no audio
    bool tuning = false;          // the station is chosen and not heard yet
    int mode = 0;                 // 0 .. MODES - 1
    uint32_t pressed = 0;         // bit per Button that is held down
    float opening = 1.0f;         // the monkey's arms: 0 on a cymbal hit
    int bank = 0;                 // the bank that the preset keys show, 0-based (BAND changes it)
    int stations = PRESETS;       // how many there are; a key with none is dim
};

class HeadUnit {
  public:
    // `samples`: SAMPLES values, or null for silence. `seconds`: any clock that goes on while the picture
    // is shown. Returns layout(wide)'s width x height pixels, bytes R, G, B, A.
    const uint8_t* draw(const State& state, const float* samples, double seconds, bool wide);

    // The analyzer's bars after the last draw(), 0 .. 1.
    float band(int i) const { return bars_[i]; }

  private:
    void analyze(const float* samples, float dt);
    void draw_faceplate(const State& s, bool wide);
    void draw_display(const State& s, const float* samples, const Rect& r, double seconds, float dt, bool wide);
    void draw_bars(const Rect& r);
    void draw_scope(const Rect& r, const float* samples);
    void draw_tunnel(const Rect& r, const State& s, float dt);

    pt::ui::Canvas canvas_;
    std::vector<uint8_t> out_;
    paint::Surface plate_;        // all but the display, kept while plateShows_ stays
    uint32_t plateShows_ = ~0u;
    float bars_[BANDS] = {};
    float peaks_[BANDS] = {};
    float held_[BANDS] = {};      // seconds the peak has stood
    double last_ = -1.0;
    double scrollFrom_ = 0.0;
    std::string scrollStation_;
    float travel_ = 0.0f;         // the tunnel's distance
};

}  // namespace face
