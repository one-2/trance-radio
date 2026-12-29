// SPDX-License-Identifier: GPL-3.0-or-later
#include "composer.h"

#include <algorithm>

namespace radio {
namespace {

constexpr int SCALE[MODES][7] = {
    {0, 2, 3, 5, 7, 8, 10},   // minor
    {0, 2, 3, 5, 7, 8, 11},   // harmonic minor
    {0, 1, 3, 5, 7, 8, 10},   // phrygian
    {0, 2, 3, 5, 7, 9, 10},   // dorian
};

// Semitones above the key of scale step `d` (any integer).
int scale_semi(int mode, int d) {
    int oct = d / 7, i = d % 7;
    if (i < 0) { i += 7; --oct; }
    return SCALE[mode][i] + 12 * oct;
}

// The CHD chord the scale puts on degree `d`: 0 major, 1 minor, 4 diminished, 5 augmented.
int triad_type(int mode, int d) {
    const int root = scale_semi(mode, d);
    const int third = scale_semi(mode, d + 2) - root;
    const int fifth = scale_semi(mode, d + 4) - root;
    if (third == 3) return fifth == 6 ? 4 : 1;
    return fifth == 8 ? 5 : 0;
}

uint64_t mix(uint64_t a, uint64_t b) {
    Rng r(a ^ (b * 0xD6E8FEB86659FD93ULL));
    return r.next();
}

int clampi(int v, int lo, int hi) { return std::min(hi, std::max(lo, v)); }

void put(Unit& u, int t, int bar, int step, int note, int inst, int vol) {
    Cell& c = u.cells[t][bar][step];
    c.note = static_cast<int8_t>(note);
    c.inst = static_cast<uint8_t>(inst);
    c.vol  = static_cast<uint8_t>(clampi(vol, 1, 0x7F));
}
void fx(Unit& u, int t, int bar, int step, int slot, int type, int value) {
    Cell& c = u.cells[t][bar][step];
    c.fx[slot]  = static_cast<uint8_t>(type);
    c.val[slot] = static_cast<uint8_t>(clampi(value, 0, 255));
}

// A MIDI note of pitch class `pc` in the octave that starts at `low`.
int in_octave(int pc, int low) { return low + ((pc - low) % 12 + 12) % 12; }

int differing(const std::array<int8_t, MOTIF_STEPS>& a, const std::array<int8_t, MOTIF_STEPS>& b) {
    int d = 0;
    for (int i = 0; i < MOTIF_STEPS; ++i) d += a[i] != b[i];
    return d;
}

constexpr int KICK_NOTE = 36, CLAP_NOTE = 50, HAT_NOTE = 72, NOISE_NOTE = 60;

}  // namespace

uint64_t note_hash(const Unit& u) {
    uint64_t h = 0xCBF29CE484222325ULL;
    for (int t = 0; t < TRACKS; ++t)
        for (int b = 0; b < BARS; ++b)
            for (int s = 0; s < STEPS; ++s) {
                const Cell& c = u.cells[t][b][s];
                int n = c.note;
                if (n >= 0 && (t == T_BASS || t == T_ACID || t == T_PAD || t == T_LEAD)) n = n - u.key + 128;
                h = (h ^ static_cast<uint64_t>((n + 2) * 16 + c.inst)) * 0x100000001B3ULL;
            }
    return h;
}

Composer::Composer(uint64_t seed) {
    s_.seed = seed;
    Rng r(mix(seed, 0x5EED));
    s_.key = r.range(12);
    s_.mode = MINOR;
    s_.bpm = r.between(134, 140);
    begin_cycle();
}

void Composer::begin_cycle() {
    Rng r(mix(s_.seed, 0x10000ULL + s_.cycle));
    if (s_.cycle > 0) {
        // Around the circle of fifths, sometimes to the relative major's side. Never the same key.
        static constexpr int MOVES[6] = {7, 7, 7, 5, 3, 10};
        s_.key = (s_.key + MOVES[r.range(6)]) % 12;
        const int m = r.range(100);
        s_.mode = m < 70 ? MINOR : m < 80 ? HARMONIC_MINOR : m < 90 ? PHRYGIAN : DORIAN;
        s_.bpm = clampi(s_.bpm + r.between(-2, 2), 132, 142);
    }

    // The form: intro, build, drop, breakdown, build, drop.
    const uint8_t sections[6] = {INTRO, BUILD, DROP, BREAKDOWN, BUILD, DROP};
    const uint8_t units[6] = {2, 1, static_cast<uint8_t>(r.between(2, 4)), 2, 1, static_cast<uint8_t>(r.between(2, 4))};
    s_.planLen = 6;
    s_.planPos = 0;
    s_.unitInSection = 0;
    for (int i = 0; i < 6; ++i) { s_.planSection[i] = sections[i]; s_.planUnits[i] = units[i]; }

    Motifs& m = s_.motifs;
    // Chords: a walk from the tonic that skips diminished and augmented triads.
    m.degree[0] = 0;
    for (int i = 1; i < 4; ++i) {
        static constexpr int CHOICE[6] = {5, 3, 6, 2, 4, 5};
        int d = 0;
        for (int tries = 0; tries < 16; ++tries) {
            d = CHOICE[r.range(6)];
            if (d != m.degree[i - 1] && triad_type(s_.mode, d) <= 1) break;
            d = 0;
        }
        m.degree[i] = static_cast<uint8_t>(d);
    }
    static constexpr uint8_t BASS[5] = {0x0E, 0x04, 0x0C, 0x0A, 0x06};
    m.bassSteps  = BASS[r.range(5)];
    // ⚠️ Two statements: the order of two calls in one expression differs between compilers.
    const uint64_t first = r.next();
    m.bassOctave = static_cast<uint8_t>(first & r.next() & 0xFF);
    for (int i = 0; i < 16; ++i) {
        static constexpr int DEG[8] = {0, 0, 0, 7, 2, 4, 6, 1};
        m.acid[i] = r.chance(72) ? static_cast<int8_t>(DEG[r.range(8)]) : REST;
        m.acidAccent[i] = r.chance(25);
    }
    // Lead: a walk over scale steps, on a random rhythm. Redrawn while it is near an earlier one.
    for (int attempt = 0; attempt < 32; ++attempt) {
        int d = 7 + 2 * r.range(3);
        for (int i = 0; i < MOTIF_STEPS; ++i) {
            const bool strong = i % 4 == 0;
            if (r.chance(strong ? 70 : 32)) {
                d = clampi(d + r.between(-3, 3), 4, 14);
                m.lead[i] = static_cast<int8_t>(strong ? (d / 2) * 2 : d);   // strong steps: chord tones
            } else {
                m.lead[i] = REST;
            }
        }
        const uint32_t n = std::min<uint32_t>(s_.leadCount, MOTIF_HISTORY);
        bool near = false;
        for (uint32_t i = 0; i < n; ++i) near = near || differing(m.lead, s_.leadHistory[i]) < MOTIF_DISTANCE;
        if (!near) break;
    }
    s_.leadHistory[s_.leadCount % MOTIF_HISTORY] = m.lead;
    ++s_.leadCount;

    Patch& p = m.patch;
    p.acidCutoff = static_cast<uint8_t>(r.between(0x38, 0x70));
    p.acidReso   = static_cast<uint8_t>(r.between(0xA8, 0xE8));
    p.acidEnv    = static_cast<uint8_t>(r.between(0x60, 0xC0));
    p.acidDecay  = static_cast<uint8_t>(r.between(0x50, 0x90));
    p.acidDist   = static_cast<uint8_t>(r.between(0x00, 0x50));
    p.leadCutoff = static_cast<uint8_t>(r.between(0x78, 0xC0));
    p.delayFeedback = static_cast<uint8_t>(r.between(0x50, 0x80));
    p.reverbDecay   = static_cast<uint8_t>(r.between(0x78, 0xA8));
}

void Composer::skip_section() {
    s_.unitInSection = 0;
    if (++s_.planPos >= s_.planLen) {
        ++s_.cycle;
        begin_cycle();
    }
}

void Composer::arrange(Unit& u, const Controls& c, Rng& rng, int section, int pos, int len) const {
    const Motifs& m = s_.motifs;
    const int energy = c.energy, density = c.density;
    const bool drop = section == DROP, intro = section == INTRO, build = section == BUILD,
               brk = section == BREAKDOWN;

    for (int bar = 0; bar < BARS; ++bar) {
        const int chord = bar / 2;
        const int rootPc = (u.key + u.chordRoot[chord]) % 12;
        const bool lastBar = bar == BARS - 1;

        for (int step = 0; step < STEPS; ++step) {
            const int beatStep = step % 4;
            // ── drums ──
            if (!brk && beatStep == 0 && !(build && lastBar && step >= 8))
                put(u, T_KICK, bar, step, KICK_NOTE, I_KICK, 0x7F);
            if ((drop || (intro && pos > 0)) && (step == 4 || step == 12))
                put(u, T_CLAP, bar, step, CLAP_NOTE, I_CLAP, drop ? 0x68 : 0x48);
            if (!brk && beatStep == 2)
                put(u, T_HATS, bar, step, HAT_NOTE, drop && energy >= 30 ? I_OPENHAT : I_HAT, 0x60);
            else if (drop && energy >= 45 && rng.chance(energy))
                put(u, T_HATS, bar, step, HAT_NOTE, I_HAT, beatStep == 0 ? 0x20 : 0x30);

            // ── bass: the steps between the kicks ──
            if (drop || (intro && (pos > 0 || bar >= 4)) || (build && !lastBar)) {
                const int beat = (bar % 2) * 4 + step / 4;
                if (m.bassSteps & (1 << beatStep)) {
                    const int up = (beatStep == 3 && (m.bassOctave & (1 << beat))) ? 12 : 0;
                    put(u, T_BASS, bar, step, in_octave(rootPc, 33) + up, I_BASS, drop ? 0x70 : 0x58);
                } else if (beatStep == 0) {
                    put(u, T_BASS, bar, step, NOTE_OFF, I_BASS, 0x7F);
                }
            }
        }
    }

    // ── build: a snare roll that doubles its rate, a noise riser, the filters open ──
    if (build) {
        for (int bar = 0; bar < BARS; ++bar) {
            const int every = bar < 4 ? 4 : bar < 6 ? 2 : 1;
            for (int step = 0; step < STEPS; step += every)
                put(u, T_CLAP, bar, step, CLAP_NOTE, I_CLAP, 0x20 + (bar * 16 + step) * 0x58 / 128);
            for (int step = 0; step < STEPS; step += 2) {
                put(u, T_FX, bar, step, NOISE_NOTE, I_RISER, 0x10 + (bar * 16 + step) * 0x48 / 128);
                fx(u, T_FX, bar, step, 0, FXN_HPF, 0x20 + (bar * 16 + step));
            }
        }
    }

    // ── pad: one chord every 2 bars ──
    if (drop || brk || build || (intro && pos > 0)) {
        for (int chord = 0; chord < 4; ++chord) {
            const int bar = chord * 2;
            const int root = in_octave((u.key + u.chordRoot[chord]) % 12, 52);
            put(u, T_PAD, bar, 0, root, I_PAD, brk ? 0x68 : 0x48);
            fx(u, T_PAD, bar, 0, 0, FXN_CHORD, u.chordType[chord] * 16 + rng.range(3));
            fx(u, T_PAD, bar, 0, 1, FXN_REVERB, brk ? 0xB0 : 0x60);
        }
    } else {
        put(u, T_PAD, 0, 0, NOTE_OFF, I_PAD, 0x7F);
    }

    // ── acid: a 16-step line that changes a little every unit ──
    const bool acid = (drop && energy >= 20) || (build) || (intro && pos > 0) || (brk && pos + 1 == len);
    if (acid) {
        std::array<int8_t, 16> line = m.acid;
        const int changes = 1 + pos + density / 40;
        for (int i = 0; i < changes; ++i) {
            const int at = rng.range(16);
            line[at] = rng.chance(density) ? static_cast<int8_t>(rng.between(0, 7)) : REST;
        }
        for (int bar = 0; bar < BARS; ++bar) {
            const int degree = m.degree[bar / 2];
            for (int step = 0; step < STEPS; ++step) {
                const int open = build ? 0x30 + (bar * 16 + step) * 0xB0 / 128 : brk ? 0x40 : intro ? 0x58 : -1;
                if (line[step] >= 0) {
                    const int note = in_octave(u.key, 36) + scale_semi(u.mode, degree + line[step]);
                    put(u, T_ACID, bar, step, note, I_ACID, m.acidAccent[step] ? 0x68 : 0x3C);
                    if (open >= 0) fx(u, T_ACID, bar, step, 0, FXN_LPF, open);
                    if (step == 14) fx(u, T_ACID, bar, step, 1, FXN_DELAY, 0x80);
                } else {
                    put(u, T_ACID, bar, step, NOTE_OFF, I_ACID, 0x7F);
                }
            }
        }
    } else {
        put(u, T_ACID, 0, 0, NOTE_OFF, I_ACID, 0x7F);
    }

    // ── lead: the motif over each chord; the second half of each 4 bars answers ──
    const bool lead = (drop && (pos > 0 || energy >= 70)) || brk;
    if (lead) {
        for (int bar = 0; bar < BARS; ++bar) {
            const int degree = m.degree[bar / 2];
            for (int step = 0; step < STEPS; ++step) {
                const int i = (bar % 2) * STEPS + step;
                int d = m.lead[i];
                if (brk && step % 2 != 0) d = REST;
                if (bar >= 4 && i >= 24 && d >= 0) d = 7 + (d + pos + bar) % 5;
                if (d >= 0 && (step % 4 == 0 || rng.chance(40 + density))) {
                    int note = in_octave(u.key, 48) + scale_semi(u.mode, degree + d);
                    while (note > 88) note -= 12;
                    put(u, T_LEAD, bar, step, note, I_LEAD, step % 4 == 0 ? 0x60 : 0x48);
                    fx(u, T_LEAD, bar, step, 0, FXN_DELAY, brk ? 0x90 : 0x48);
                    if (brk) fx(u, T_LEAD, bar, step, 1, FXN_REVERB, 0xA0);
                }
            }
        }
    } else {
        put(u, T_LEAD, 0, 0, NOTE_OFF, I_LEAD, 0x7F);
    }

    // ── fx: stabs in the drop, one crash of noise at each section start ──
    if (!build) {
        if (pos == 0) {
            put(u, T_FX, 0, 0, NOISE_NOTE, I_RISER, 0x50);
            fx(u, T_FX, 0, 0, 1, FXN_REVERB, 0xC0);
        }
        if (drop && energy >= 40) {
            const int at = 2 + 4 * rng.range(4);
            for (int bar = 3; bar < BARS; bar += 4)
                put(u, T_FX, bar, at, in_octave((u.key + u.chordRoot[bar / 2]) % 12, 48), I_STAB, 0x50);
        }
    }
}

// The last bar's fill and ghost notes: what makes two units of one section differ.
void Composer::vary(Unit& u, Rng& rng) const {
    const int t = (u.section == BREAKDOWN) ? T_FX : T_CLAP;
    const int hits = rng.between(1, 4);
    for (int i = 0; i < hits; ++i) {
        const int step = rng.between(8, 15);
        if (t == T_FX) put(u, t, BARS - 1, step, NOISE_NOTE, I_RISER, rng.between(0x18, 0x40));
        else put(u, t, BARS - 1, step, CLAP_NOTE, I_CLAP, rng.between(0x18, 0x48));
    }
    const int ghostBar = rng.range(BARS), ghost = rng.range(STEPS);
    if (u.cells[T_HATS][ghostBar][ghost].note == NOTE_EMPTY)
        put(u, T_HATS, ghostBar, ghost, HAT_NOTE, I_HAT, rng.between(0x14, 0x2C));
}

void Composer::compose(Unit& u, const Controls& c, bool advanceForm, int section) {
    u = Unit{};
    const int planned = s_.planSection[s_.planPos];
    const int sec = section >= 0 ? section : planned;
    const int pos = advanceForm ? s_.unitInSection : 0;
    const int len = advanceForm ? s_.planUnits[s_.planPos] : 1;

    u.index = s_.unitIndex;
    u.cycle = s_.cycle;
    u.section = sec;
    u.unitInSection = pos;
    u.sectionUnits = len;
    u.bpm = c.bpm ? clampi(c.bpm, MIN_BPM, MAX_BPM) : s_.bpm;
    u.key = c.key >= 0 ? c.key % 12 : s_.key;
    u.mode = c.mode >= 0 ? c.mode % MODES : s_.mode;
    u.patch = s_.motifs.patch;
    u.patch.delayWet  = static_cast<uint8_t>(sec == BREAKDOWN ? 0x80 : 0x58);
    u.patch.reverbWet = static_cast<uint8_t>(sec == BREAKDOWN ? 0x90 : 0x60);
    u.patch.acidCutoff = static_cast<uint8_t>(clampi(u.patch.acidCutoff + (c.energy - 60) / 2 + pos * 6, 0, 255));
    for (int i = 0; i < 4; ++i) {
        const int d = s_.motifs.degree[i];
        u.chordRoot[i] = static_cast<uint8_t>(scale_semi(u.mode, d) % 12);
        const int type = triad_type(u.mode, d);
        u.chordType[i] = static_cast<uint8_t>(type <= 1 ? type : 1);
    }

    const uint64_t recent = std::min<uint64_t>(s_.hashCount, UNIT_HISTORY);
    for (int attempt = 0;; ++attempt) {
        Rng rng(mix(mix(s_.seed, s_.unitIndex), 0x7000ULL + static_cast<uint64_t>(attempt)));
        for (auto& t : u.cells)
            for (auto& b : t)
                for (Cell& cell : b) cell = Cell{};
        arrange(u, c, rng, sec, pos, len);
        vary(u, rng);
        const uint64_t h = note_hash(u);
        bool seen = false;
        for (uint64_t i = 0; i < recent && !seen; ++i) seen = s_.unitHash[i] == h;
        if (!seen || attempt >= 63) {
            if (seen) ++s_.repeatFallbacks;
            s_.unitHash[s_.hashCount % UNIT_HISTORY] = h;
            ++s_.hashCount;
            break;
        }
    }

    ++s_.unitIndex;
    if (advanceForm && ++s_.unitInSection >= s_.planUnits[s_.planPos]) skip_section();
}

}  // namespace radio
