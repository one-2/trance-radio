// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A picture of the TranceTracker PHRASE screen for the radio, drawn by the engine's own UI. It reads the
// song and the sequencer and takes no input. The screen follows one track and moves to the next track
// that has notes after every FOLLOW_BARS bars.
#include <cstdint>

#include "radio.h"
#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/engine_feed.h"
#include "ui/layout.h"

namespace radio {

constexpr int FOLLOW_BARS = 2;

class TrackerScreen {
  public:
    TrackerScreen();

    // Draws what `radio` plays at the end of its last render(). `now_ms` is the audio's own time.
    // The result is pt::ui::DESIGN_W x DESIGN_H pixels, ARGB.
    const uint32_t* draw(Radio& radio, long long now_ms);

    int track() const { return track_; }   // 0-7, the one on the screen

  private:
    void follow(const songcore::Project& p);

    pt::ui::AppState state_;
    pt::ui::EngineFeed feed_;
    pt::ui::TrackerLayout layout_;
    pt::ui::Canvas canvas_;
    int track_ = -1;
    int bar_ = -1;         // the chain row last seen
    int barsShown_ = 0;    // bars since the screen took this track
};

}  // namespace radio
