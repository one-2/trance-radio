// SPDX-License-Identifier: GPL-3.0-or-later
#include "screen.h"

#include "songcore/host.h"

namespace radio {

namespace {

bool has_notes(const songcore::Project& p, int phrase) {
    if (phrase < 0) return false;
    for (const songcore::PhraseStep& s : p.phrases[static_cast<size_t>(phrase)].steps)
        if (songcore::step_has_note(s)) return true;
    return false;
}

}  // namespace

TrackerScreen::TrackerScreen() {
    state_.currentScreen = pt::ui::ScreenType::PHRASE;
    state_.phraseCursor = {-1, -1};   // nothing can be edited: no cursor
}

// Changes the track on a bar line only, unless the screen has none yet.
void TrackerScreen::follow(const songcore::Project& p) {
    int bar = -1;
    for (const pt::ui::TrackPlayhead& ph : state_.playheads)
        if (ph.chainRow >= 0) { bar = ph.chainRow; break; }
    const bool newBar = bar >= 0 && bar != bar_;
    if (newBar) {
        bar_ = bar;
        ++barsShown_;
    }
    const bool here = track_ >= 0 && has_notes(p, state_.playheads[track_].phraseId);
    if (here && !(newBar && barsShown_ >= FOLLOW_BARS)) return;
    if (!here && !newBar && track_ >= 0) return;
    for (int i = 1; i <= 8; ++i) {
        const int t = (track_ + i + 8) % 8;
        if (!has_notes(p, state_.playheads[t].phraseId)) continue;
        track_ = t;
        barsShown_ = 0;
        return;
    }
}

const uint32_t* TrackerScreen::draw(Radio& radio, long long now_ms) {
    songcore::SongcoreHost& host = radio.host();
    state_.project = &host.edit_project();
    state_.isPlaying = host.is_playing();
    for (int t = 0; t < 8; ++t) {
        const songcore::PlaybackPosition pos = host.playheads(t);
        state_.playheads[t] = {pos.songRow, pos.chainId, pos.chainRow, pos.phraseId, pos.phraseStep};
    }
    state_.trackMask = host.track_mask();
    follow(*state_.project);
    if (track_ >= 0 && state_.playheads[track_].phraseId >= 0) {
        // The header reads "PHRASE 12  C02/3  S00 T3": the phrase, and where the song plays it.
        const pt::ui::TrackPlayhead& ph = state_.playheads[track_];
        state_.currentPhrase = ph.phraseId;
        state_.currentChain = ph.chainId;
        state_.chainCursor.row = ph.chainRow;
        state_.songCursor = {ph.songRow, track_ + 1};
    }
    feed_.poll(radio.engine(), host, state_, now_ms);
    canvas_.begin_frame(now_ms);
    layout_.draw(canvas_, state_);
    return canvas_.pixels();
}

}  // namespace radio
