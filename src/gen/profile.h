// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A profile is a whole style as data: tempo, harmony, form, patterns, instruments, send effects.
// The files are profiles/*.prof; the format is described in docs/PROFILES.md. The build puts their
// text into the program. A Profile is read once and never changes.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "unit.h"

namespace radio {

enum Part { P_KICK, P_CLAP, P_HATS, P_BASS, P_SEQ, P_PAD, P_LEAD, P_STAB, P_SEQ2, PARTS };

constexpr int SEQ_MAX = 32;   // steps of a sequence

// A chord of a progression is one int: the scale degree, a quality and a flat. Without `harmony =
// chord` it is the plain degree.
enum ChordQuality { Q_SCALE, Q_MAJOR, Q_MINOR };
constexpr int chord_code(int degree, int quality, bool flat) { return degree | quality << 4 | (flat ? 64 : 0); }
constexpr int chord_degree(int code) { return code & 15; }
constexpr int chord_quality(int code) { return (code >> 4) & 3; }
constexpr bool chord_flat(int code) { return (code & 64) != 0; }

// From which point of a section a part plays.
struct PlayRule {
    bool on = false;
    int  fromUnit = 0;       // @N: from unit N of the section (0 = first)
    bool lastUnit = false;   // @last: only in the section's last unit
    bool half = false;       // @half: the first unit starts at its fifth bar
    bool cut = false;        // @cut: silent in the second half of the section's last bar
    int  energy = 0;         // @eN: only when energy >= N
};

struct SectionDef {
    int  unitsLo = 0, unitsHi = 0;   // 0 = the profile does not define this section
    std::array<PlayRule, PARTS> play{};
    int  lpfFrom = -1, lpfTo = -1;   // sequence low-pass, from the first to the last bar of the section
    bool roll = false, riser = false, crash = false, leadThin = false, openHats = false;
    bool padHold = false;            // held chords here, whatever the pad's pattern
    int  padVol = 0x48, leadVol = 0x60;
    int  reverbWet = 0x60, delayWet = 0x58;
    std::vector<int> keyShift;       // semitones above the key, one per cycle; empty = no key change
};

struct PartDef {
    std::vector<std::string> patterns;   // 16 characters each; one is picked per cycle
    int low = 36;                        // lowest MIDI note of the part's octave
    int vol = 0x60;
    int delay = 0;                       // delay send on the part's notes (00 = the instrument's own)
    int jump = 0;                        // bass: percent of beats whose last 16th jumps an octave
    int ghost = 0;                       // hats: percent of free steps with a quiet extra hit, at energy 100
    // sequences
    std::vector<int> lengths{16}, rates{1}, degrees{0};
    int density = 70, accent = 25, mutate = 1, gate = 0;
    bool evolve = false;                 // changes stay and add up until the next cycle
    bool followChord = true;             // false: the sequence or pad stays on the key (a drone)
    // lead
    bool loop = false;                   // a short figure that repeats, with the sequences' keys
    bool arp = false;
    std::vector<int> arpShape{0, 1, 2, 3};
    int strong = 70, weak = 32, grid = 1;
    // stab, pad
    int every = 4;
    bool chord = false;                  // play the chord (CHD), not one note; a pad does unless it says off
    // pad
    int chordKind = 0;                   // 0 triad, 1 seventh, 2 add9, 3 sus2
};

enum SynthType { S_ACID, S_MONO, S_POLY, S_HOOVER, S_MACRO, S_FM, S_SAMPLE, SYNTH_TYPES };

struct FmOp {
    int ratio100 = 100;                  // frequency ratio × 100
    int level = 99;                      // 0-99
    std::array<int, 4> rate{99, 99, 99, 99};
    std::array<int, 4> env{99, 99, 99, 0};
};

struct InstDef {
    bool defined = false;
    int type = S_POLY;
    int volume = 0x80, reverb = 0, delay = 0, chorus = 0, pan = 0x80;
    // EQ, in Hz and dB; 0 Hz = that band is off
    int lowCut = 0, highCut = 0, bellHz = 0, bellDb = 0;
    // SAMPLE: a file of sounds/Samples/Factory, and semitones up from its own pitch
    std::string sample;
    int tune = 0;
    bool envelope = false;   // hold or decay given: a SAMPLE is cut short by them
    // MACRO
    std::string model;
    int timbre = 128, color = 128, hold = 0, decay = 40;
    // virtual analog: parameter names of the engine
    std::vector<std::pair<std::string, int>> params;
    // FM, two operators
    FmOp mod, car;
    int feedback = 0;
};

struct VaryDef {
    int inst = 0;
    std::string param;
    int lo = 0, hi = 0;
};

struct EffectsDef {
    int reverbAlgo = 2, reverbSize = 0x60, reverbDecayLo = 0x78, reverbDecayHi = 0xA8, reverbDamp = 0x80;
    int delayTime = 10, delayFeedbackLo = 0x50, delayFeedbackHi = 0x80, delayTone = 0xFF, delayReverb = 0x20;
    bool delayPong = false;
    int chorusMode = 0, chorusWet = 0x80;
    // filters on what goes into the reverb and the delay, in Hz (0 = off), and the reverb's pre-delay
    int reverbLowCut = 0, reverbHighCut = 0, delayLowCut = 0, delayHighCut = 0, reverbPre = 0;
};

struct Profile {
    std::string name, title;
    // Where the originals are: a page of the artist or label, and what the link says. Both empty = no link.
    std::string link, linkText;
    int bpmLo = 134, bpmHi = 140, bpmSetLo = 130, bpmSetHi = 145, bpmDrift = 2;
    std::array<int, MODES> modeWeight{};
    std::vector<int> keyMoves{7};
    std::vector<int> walk;                          // chord walk: degrees to choose from
    std::vector<std::array<int, 4>> progressions;   // else one of these, as chord codes
    bool chordHarmony = false;                      // every pitched part takes the notes of the current chord's scale
    std::vector<int> form;                          // Section values
    std::array<SectionDef, SECTIONS> sections{};
    std::array<PartDef, PARTS> parts{};
    std::array<InstDef, INSTRUMENTS> inst{};
    std::vector<VaryDef> vary;
    EffectsDef fx;
    bool fillSeq = false;                           // fills are sequence notes, not drums or noise
    bool breakFillHats = false;                     // a breakdown's fill is hats, not noise
    int limiter = 0;                                // the master limiter's input gain, 00 = x1, FF = x4
};

// Reads the text of one .prof file. False with the line and the reason in `error`.
bool parse_profile(const std::string& text, Profile& out, std::string& error);

// The built-in profiles, in a fixed order with the default ("radio") first.
const std::vector<Profile>& profiles();
int find_profile(const std::string& name);   // -1 = unknown

const char* part_name(int part);
const char* inst_name(int inst);

}  // namespace radio
