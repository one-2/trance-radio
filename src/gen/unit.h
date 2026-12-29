// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// One "unit" = 8 bars of 8 tracks. Plain data with a fixed size, so copies never allocate.
// This folder does not depend on the tracker engine.
#include <cstdint>

namespace radio {

constexpr int TRACKS = 8;
constexpr int BARS   = 8;
constexpr int STEPS  = 16;

enum Track { T_KICK, T_CLAP, T_HATS, T_BASS, T_ACID, T_PAD, T_LEAD, T_FX };
enum Inst { I_KICK, I_CLAP, I_HAT, I_OPENHAT, I_BASS, I_ACID, I_PAD, I_LEAD, I_RISER, I_STAB, INSTRUMENTS };
enum Fx : uint8_t { FXN_NONE, FXN_CHORD, FXN_LPF, FXN_HPF, FXN_REVERB, FXN_DELAY };
enum Section { INTRO, BUILD, DROP, BREAKDOWN, SECTIONS };
enum Mode { MINOR, HARMONIC_MINOR, PHRYGIAN, DORIAN, MODES };

constexpr int8_t NOTE_EMPTY = -1;
constexpr int8_t NOTE_OFF   = -2;

constexpr int MIN_BPM = 130;
constexpr int MAX_BPM = 145;

struct Cell {
    int8_t  note = NOTE_EMPTY;   // MIDI number, NOTE_EMPTY or NOTE_OFF
    uint8_t inst = 0;
    uint8_t vol  = 0x7F;         // 00-7F
    uint8_t fx[2]  = {FXN_NONE, FXN_NONE};
    uint8_t val[2] = {0, 0};
};

// Timbre and send settings that change from unit to unit.
struct Patch {
    uint8_t acidCutoff = 0x50, acidReso = 0xC0, acidEnv = 0x90, acidDecay = 0x70, acidDist = 0x20;
    uint8_t leadCutoff = 0x90;
    uint8_t delayFeedback = 0x70, delayWet = 0x60, reverbWet = 0x70, reverbDecay = 0x90;
};

struct Unit {
    uint64_t index = 0;
    uint32_t cycle = 0;
    int      section = INTRO;
    int      unitInSection = 0;
    int      sectionUnits = 1;
    int      bpm = 138;
    int      key = 9;          // 0 = C
    int      mode = MINOR;
    uint8_t  chordRoot[4] = {0, 0, 0, 0};   // semitones above the key, one chord per 2 bars
    uint8_t  chordType[4] = {1, 1, 1, 1};   // index into the tracker's CHD table
    bool     fromAgent = false;
    char     name[32] = {};
    Patch    patch;
    Cell     cells[TRACKS][BARS][STEPS];
};

inline const char* section_name(int s) {
    static const char* const N[SECTIONS] = {"intro", "build", "drop", "breakdown"};
    return (s >= 0 && s < SECTIONS) ? N[s] : "?";
}
inline const char* key_name(int k) {
    static const char* const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return N[((k % 12) + 12) % 12];
}
inline const char* mode_name(int m) {
    static const char* const N[MODES] = {"minor", "harmonic-minor", "phrygian", "dorian"};
    return (m >= 0 && m < MODES) ? N[m] : "?";
}
inline const char* track_name(int t) {
    static const char* const N[TRACKS] = {"kick", "clap", "hats", "bass", "acid", "pad", "lead", "fx"};
    return (t >= 0 && t < TRACKS) ? N[t] : "?";
}

}  // namespace radio
