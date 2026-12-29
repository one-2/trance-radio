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
    {0, 2, 4, 5, 7, 9, 11},   // major
};

// Semitones above the key of scale step `d` (any integer).
int scale_semi(const int* scale, int d) {
    int oct = d / 7, i = d % 7;
    if (i < 0) { i += 7; --oct; }
    return scale[i] + 12 * oct;
}
int scale_semi(int mode, int d) { return scale_semi(SCALE[mode], d); }

// The notes that every pitched part uses while one chord sounds: the key's scale, with the chord's
// root, third and fifth written over it. A major V thus brings the raised seventh with it, and no
// part keeps the natural one.
std::array<int, 7> chord_scale(int mode, int code) {
    std::array<int, 7> s{};
    for (int i = 0; i < 7; ++i) s[static_cast<size_t>(i)] = SCALE[mode][i];
    const int d = chord_degree(code), quality = chord_quality(code);
    const int root = scale_semi(mode, d) - (chord_flat(code) ? 1 : 0);
    int third = quality == Q_MAJOR ? 4 : 3;
    if (quality == Q_SCALE) third = scale_semi(mode, d + 2) - scale_semi(mode, d) >= 4 ? 4 : 3;
    const int tones[3] = {root, root + third, root + 7};
    for (int i = 0; i < 3; ++i) s[static_cast<size_t>((d + 2 * i) % 7)] = (tones[i] + 12) % 12;
    return s;
}

// The pad's chord from a chord scale. A colour that the scale does not hold becomes a plain triad.
int chord_in_scale(const std::array<int, 7>& s, int d, int kind) {
    const auto above = [&](int steps) { return scale_semi(s.data(), d + steps) - scale_semi(s.data(), d); };
    const bool major = above(2) == 4;
    if (kind == 1) {
        const int seventh = above(6);
        if (seventh == 10) return major ? 8 : 7;
        if (seventh == 11 && major) return 6;
    }
    if (kind == 2 && above(1) == 2) return major ? 11 : 12;
    if (kind == 3 && above(1) == 2) return 2;
    return major ? 0 : 1;
}

// The CHD chord the scale puts on degree `d`: 0 major, 1 minor, 4 diminished, 5 augmented.
int triad_type(int mode, int d) {
    const int root = scale_semi(mode, d);
    const int third = scale_semi(mode, d + 2) - root;
    const int fifth = scale_semi(mode, d + 4) - root;
    if (third == 3) return fifth == 6 ? 4 : 1;
    return fifth == 8 ? 5 : 0;
}

// The chord a pad plays on degree `d`, as the profile asks. A diminished triad becomes minor.
int pad_chord(int mode, int d, int kind) {
    const int triad = triad_type(mode, d);
    const bool major = triad == 0 || triad == 5;
    if (kind == 1) {
        const int seventh = scale_semi(mode, d + 6) - scale_semi(mode, d);
        return major ? (seventh == 11 ? 6 : 8) : 7;
    }
    if (kind == 2) return major ? 11 : 12;
    if (kind == 3) return 2;
    return major ? 0 : 1;
}

uint64_t mix(uint64_t a, uint64_t b) {
    Rng r(a ^ (b * 0xD6E8FEB86659FD93ULL));
    return r.next();
}

uint64_t name_hash(const std::string& s) {
    uint64_t h = 0xCBF29CE484222325ULL;
    for (char c : s) h = (h ^ static_cast<uint8_t>(c)) * 0x100000001B3ULL;
    return h;
}

int clampi(int v, int lo, int hi) { return std::min(hi, std::max(lo, v)); }

void put(Unit& u, int t, int bar, int step, int note, int inst, int vol) {
    Cell& c = u.cells[t][bar][step];
    c = Cell{};
    c.note = static_cast<int8_t>(note);
    c.inst = static_cast<uint8_t>(inst);
    c.vol  = static_cast<uint8_t>(clampi(vol, 1, 0x7F));
}
void fx(Unit& u, int t, int bar, int step, int slot, int type, int value) {
    Cell& c = u.cells[t][bar][step];
    c.fx[slot]  = static_cast<uint8_t>(type);
    c.val[slot] = static_cast<uint8_t>(clampi(value, 0, 255));
}
void off(Unit& u, int t, int bar, int step, int inst) { put(u, t, bar, step, NOTE_OFF, inst, 0x7F); }

// A MIDI note of pitch class `pc` in the octave that starts at `low`.
int in_octave(int pc, int low) { return low + ((pc - low) % 12 + 12) % 12; }

int playable(int note) {
    while (note > 96) note -= 12;
    while (note < 24) note += 12;
    return note;
}

int differing(const std::array<int8_t, MOTIF_STEPS>& a, const std::array<int8_t, MOTIF_STEPS>& b) {
    int d = 0;
    for (int i = 0; i < MOTIF_STEPS; ++i) d += a[i] != b[i];
    return d;
}

constexpr int PART_TRACK[PARTS] = {T_KICK, T_CLAP, T_HATS, T_BASS, T_ACID, T_PAD, T_LEAD, T_FX, T_FX};

// A new line: its length, its speed and its steps.
SeqLine draw_line(const PartDef& d, Rng& r) {
    SeqLine line;
    line.length = d.lengths[static_cast<size_t>(r.range(static_cast<int>(d.lengths.size())))];
    line.rate = d.rates[static_cast<size_t>(r.range(static_cast<int>(d.rates.size())))];
    for (int i = 0; i < SEQ_MAX; ++i) {
        const int degree = d.degrees[static_cast<size_t>(r.range(static_cast<int>(d.degrees.size())))];
        line.step[static_cast<size_t>(i)] = r.chance(d.density) ? static_cast<int8_t>(degree) : REST;
        line.accent[static_cast<size_t>(i)] = r.chance(d.accent);
    }
    line.step[0] = static_cast<int8_t>(d.degrees[0]);   // the line states its root
    return line;
}

// Changes `changes` steps of a line. An evolving line must move: a change that changes nothing becomes
// a rest or the root.
void mutate_line(SeqLine& line, const PartDef& d, int changes, int density, Rng& rng) {
    for (int i = 0; i < changes; ++i) {
        const size_t at = static_cast<size_t>(rng.range(line.length));
        const int degree = d.degrees[static_cast<size_t>(rng.range(static_cast<int>(d.degrees.size())))];
        int8_t next = rng.chance((d.density + density) / 2) ? static_cast<int8_t>(degree) : REST;
        if (d.evolve && next == line.step[at]) next = next == REST ? static_cast<int8_t>(d.degrees[0]) : REST;
        line.step[at] = next;
    }
}

}  // namespace

uint64_t note_hash(const Unit& u) {
    uint64_t h = 0xCBF29CE484222325ULL;
    for (int t = 0; t < TRACKS; ++t)
        for (int b = 0; b < BARS; ++b)
            for (int s = 0; s < STEPS; ++s) {
                const Cell& c = u.cells[t][b][s];
                int n = c.note;
                if (n >= 0 && t >= T_BASS && c.inst != I_RISER && c.inst != I_CRASH) n = n - u.key + 128;
                h = (h ^ static_cast<uint64_t>((n + 2) * 16 + c.inst)) * 0x100000001B3ULL;
            }
    return h;
}

Composer::Composer(uint64_t seed, int profile) {
    s_.seed = seed;
    s_.profile = profile;
    const Profile& p = this->profile();
    Rng r(mix(seed, 0x5EED ^ name_hash(p.name)));
    s_.key = r.range(12);
    s_.bpm = r.between(p.bpmLo, p.bpmHi);
    begin_cycle();
}

void Composer::begin_cycle() {
    const Profile& p = profile();
    Rng r(mix(mix(s_.seed, name_hash(p.name)), 0x10000ULL + s_.cycle));

    int total = 0;
    for (int w : p.modeWeight) total += w;
    int pick = r.range(total);
    for (int m = 0; m < MODES; ++m) {
        pick -= p.modeWeight[static_cast<size_t>(m)];
        if (pick < 0) { s_.mode = m; break; }
    }
    if (s_.cycle > 0) {
        s_.key = (s_.key + p.keyMoves[static_cast<size_t>(r.range(static_cast<int>(p.keyMoves.size())))]) % 12;
        s_.bpm = clampi(s_.bpm + r.between(-p.bpmDrift, p.bpmDrift), p.bpmLo, p.bpmHi);
    }

    s_.planLen = static_cast<int>(p.form.size());
    s_.planPos = 0;
    s_.unitInSection = 0;
    for (int i = 0; i < s_.planLen; ++i) {
        const SectionDef& sec = p.sections[static_cast<size_t>(p.form[static_cast<size_t>(i)])];
        s_.planUnits[static_cast<size_t>(i)] = static_cast<uint8_t>(r.between(sec.unitsLo, sec.unitsHi));
    }

    Motifs& m = s_.motifs;
    // Chords: a walk from the tonic that skips diminished and augmented triads, or a fixed progression.
    if (!p.walk.empty()) {
        m.degree[0] = 0;
        for (int i = 1; i < 4; ++i) {
            int d = 0;
            for (int tries = 0; tries < 16; ++tries) {
                d = p.walk[static_cast<size_t>(r.range(static_cast<int>(p.walk.size())))];
                if (d != m.degree[i - 1] && triad_type(s_.mode, d) <= 1) break;
                d = 0;
            }
            m.degree[i] = static_cast<uint8_t>(d);
        }
    } else {
        const auto& prog = p.progressions[static_cast<size_t>(r.range(static_cast<int>(p.progressions.size())))];
        for (int i = 0; i < 4; ++i) m.degree[i] = static_cast<uint8_t>(prog[static_cast<size_t>(i)]);
    }
    for (int part = 0; part < PARTS; ++part) {
        const size_t n = p.parts[static_cast<size_t>(part)].patterns.size();
        m.pattern[static_cast<size_t>(part)] = static_cast<uint8_t>(n ? r.range(static_cast<int>(n)) : 0);
    }
    m.jump = 0;
    for (int beat = 0; beat < 8; ++beat)
        if (r.chance(p.parts[P_BASS].jump)) m.jump = static_cast<uint8_t>(m.jump | (1 << beat));

    for (int which = 0; which < 2; ++which) s_.lines.seq[which] = draw_line(p.parts[which == 0 ? P_SEQ : P_SEQ2], r);
    if (p.parts[P_LEAD].loop) {
        // Its own draws, so that a profile without a loop keeps its notes.
        Rng own(mix(mix(s_.seed, name_hash(p.name)), 0x40000ULL + s_.cycle));
        s_.lines.lead = draw_line(p.parts[P_LEAD], own);
    }

    // Lead: a walk over scale steps, on a random rhythm. Redrawn while it is near an earlier one.
    const PartDef& lead = p.parts[P_LEAD];
    for (int attempt = 0; attempt < 32; ++attempt) {
        int d = 7 + 2 * r.range(3);
        for (int i = 0; i < MOTIF_STEPS; ++i) {
            const bool strong = i % 4 == 0;
            if (r.chance(strong ? lead.strong : lead.weak)) {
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

    Patch& patch = m.patch;
    patch = Patch{};
    for (size_t i = 0; i < p.vary.size(); ++i) patch.vary[i] = static_cast<uint8_t>(r.between(p.vary[i].lo, p.vary[i].hi));
    patch.delayFeedback = static_cast<uint8_t>(r.between(p.fx.delayFeedbackLo, p.fx.delayFeedbackHi));
    patch.reverbDecay = static_cast<uint8_t>(r.between(p.fx.reverbDecayLo, p.fx.reverbDecayHi));
}

void Composer::skip_section() {
    s_.unitInSection = 0;
    if (++s_.planPos >= s_.planLen) {
        ++s_.cycle;
        begin_cycle();
    }
}

void Composer::arrange(Unit& u, const Controls& c, Rng& rng, Lines& lines) const {
    const Profile& p = profile();
    const Motifs& m = s_.motifs;
    const SectionDef& sec = p.sections[static_cast<size_t>(u.section)];
    const int energy = c.energy, density = c.density;
    const int pos = u.unitInSection, len = u.sectionUnits;
    const bool lastUnit = pos + 1 == len;

    // Whether a part sounds at this place.
    const auto sounds = [&](int part, int bar, int step) {
        const PlayRule& r = sec.play[static_cast<size_t>(part)];
        if (!r.on || energy < r.energy) return false;
        if (r.lastUnit && !lastUnit) return false;
        if (r.half && pos == 0 && bar < BARS / 2) return false;
        if (!r.half && pos < r.fromUnit) return false;
        if (r.cut && lastUnit && bar == BARS - 1 && step >= STEPS / 2) return false;
        return true;
    };
    const auto pattern = [&](int part) -> const std::string* {
        const auto& v = p.parts[static_cast<size_t>(part)].patterns;
        return v.empty() ? nullptr : &v[m.pattern[static_cast<size_t>(part)] % v.size()];
    };
    // How far through the section a 16th is, 0-255.
    const auto progress = [&](int bar, int step) {
        return (pos * BARS * STEPS + bar * STEPS + step) * 256 / (len * BARS * STEPS);
    };

    // The scale and the root's scale degree of each chord. Without chord harmony: the key's own scale.
    std::array<std::array<int, 7>, 4> scales{};
    std::array<int, 4> degrees{};
    for (size_t i = 0; i < 4; ++i) {
        degrees[i] = p.chordHarmony ? chord_degree(m.degree[i]) : m.degree[i];
        if (p.chordHarmony) scales[i] = chord_scale(u.mode, m.degree[i]);
        else std::copy(SCALE[u.mode], SCALE[u.mode] + 7, scales[i].begin());
    }

    // ── drums ──
    const std::string* kick = pattern(P_KICK);
    const std::string* clap = pattern(P_CLAP);
    const std::string* hats = pattern(P_HATS);
    for (int bar = 0; bar < BARS; ++bar)
        for (int step = 0; step < STEPS; ++step) {
            const size_t at = static_cast<size_t>(step);
            if (sounds(P_KICK, bar, step) && (*kick)[at] != '.')
                put(u, T_KICK, bar, step, KICK_NOTE, I_KICK, (*kick)[at] == 'o' ? 0x50 : p.parts[P_KICK].vol);
            if (sounds(P_CLAP, bar, step) && (*clap)[at] != '.')
                put(u, T_CLAP, bar, step, CLAP_NOTE, I_CLAP, (*clap)[at] == 'o' ? 0x30 : p.parts[P_CLAP].vol);
            if (sounds(P_HATS, bar, step)) {
                const char h = (*hats)[at];
                const int ghost = p.parts[P_HATS].ghost * energy / 100;
                if (h == 'o' && sec.openHats && energy >= 30) put(u, T_HATS, bar, step, HAT_NOTE, I_OPENHAT, p.parts[P_HATS].vol);
                else if (h == 'o' || h == 'x' || h == 'X') put(u, T_HATS, bar, step, HAT_NOTE, I_HAT, h == 'X' ? 0x7F : p.parts[P_HATS].vol);
                else if (ghost > 0 && rng.chance(ghost)) put(u, T_HATS, bar, step, HAT_NOTE, I_HAT, step % 4 == 0 ? 0x20 : 0x30);
            }
        }

    // ── bass ──
    const std::string* bass = pattern(P_BASS);
    bool bassSilent = true;
    for (int bar = 0; bar < BARS; ++bar) {
        const int root = in_octave((u.key + u.chordRoot[bar / 2]) % 12, p.parts[P_BASS].low);
        for (int step = 0; step < STEPS; ++step) {
            if (!sounds(P_BASS, bar, step)) continue;
            const char b = (*bass)[static_cast<size_t>(step)];
            const int beat = (bar % 2) * 4 + step / 4;
            if (b == '-') {
                off(u, T_BASS, bar, step, I_BASS);
            } else if (b != '.') {
                const size_t ch = static_cast<size_t>(bar / 2);
                // `b`: the key's seventh above the root; with chord harmony, the chord scale's own seventh.
                const int seventh = p.chordHarmony ? scale_semi(scales[ch].data(), degrees[ch] + 6) -
                                                         scale_semi(scales[ch].data(), degrees[ch])
                                                   : scale_semi(u.mode, 6);
                int up = b == 'o' ? 12 : b == '5' ? 7 : b == 'b' ? seventh : 0;
                if (b == 'x' && step % 4 == 3 && (m.jump & (1 << beat))) up = 12;
                put(u, T_BASS, bar, step, playable(root + up), I_BASS, p.parts[P_BASS].vol + (b == 'X' ? 0x18 : 0));
                bassSilent = false;
            }
        }
    }
    if (bassSilent) off(u, T_BASS, 0, 0, I_BASS);

    // ── build: a snare roll that doubles its rate, a noise riser ──
    for (int bar = 0; bar < BARS; ++bar) {
        const int every = bar < 4 ? 4 : bar < 6 ? 2 : 1;
        if (sec.roll && lastUnit)
            for (int step = 0; step < STEPS; step += every)
                put(u, T_CLAP, bar, step, CLAP_NOTE, I_CLAP, 0x20 + (bar * 16 + step) * 0x58 / 128);
        if (sec.riser)
            for (int step = 0; step < STEPS; step += 2) {
                const int x = progress(bar, step);
                put(u, T_FX, bar, step, NOISE_NOTE, I_RISER, 0x10 + x * 0x48 / 256);
                fx(u, T_FX, bar, step, 0, FXN_HPF, 0x20 + x * 0x80 / 256);
            }
    }

    // ── pad: one chord every 2 bars, or the chord in the rhythm of the pattern ──
    const std::string* gate = sec.padHold ? nullptr : pattern(P_PAD);
    const PartDef& pad = p.parts[P_PAD];
    bool padPlayed = false;
    for (int bar = 0; bar < BARS; ++bar)
        for (int step = 0; step < STEPS; ++step) {
            if (!sounds(P_PAD, bar, step)) continue;
            const bool fixedStart = !gate && bar % 2 == 0 && step == 0;
            const char g = gate ? (*gate)[static_cast<size_t>(step)] : '.';
            if (g == '-' || (p.chordHarmony && g == '.' && !fixedStart && bar % 2 == 0 && step == 0)) {
                off(u, T_PAD, bar, step, I_PAD);
            } else if (fixedStart || g != '.') {
                const int chord = bar / 2;
                const int root = in_octave((u.key + (pad.followChord ? u.chordRoot[chord] : 0)) % 12, pad.low);
                const int type = pad.followChord ? u.chordType[chord] : pad_chord(u.mode, 0, pad.chordKind);
                put(u, T_PAD, bar, step, root, I_PAD, sec.padVol);
                // The low digit is the inversion. One per cycle: a gated pad repeats its chord exactly.
                // The draw stays, so that the random notes after it do not move.
                rng.range(3);
                if (pad.chord) fx(u, T_PAD, bar, step, 0, FXN_CHORD, type * 16 + static_cast<int>(s_.cycle % 3));
                padPlayed = true;
            }
        }
    if (!padPlayed) off(u, T_PAD, 0, 0, I_PAD);

    // ── sequences ──
    for (int which = 0; which < 2; ++which) {
        const int part = which == 0 ? P_SEQ : P_SEQ2;
        const int track = PART_TRACK[part];
        const int inst = which == 0 ? I_ACID : I_STAB;
        const PartDef& d = p.parts[static_cast<size_t>(part)];
        if (!sec.play[static_cast<size_t>(part)].on) {
            // With chord harmony the second line ends here too: its last note may not fit the next chord.
            if (which == 0 || (p.chordHarmony && !sec.play[P_STAB].on)) off(u, track, 0, 0, inst);
            continue;
        }
        SeqLine line = lines.seq[which];
        // A few notes change in every unit; more late in a section and at a high density.
        const int changes = d.mutate ? d.mutate + (d.evolve ? 0 : pos) + density / 40 : 0;
        mutate_line(line, d, changes, density, rng);
        if (d.evolve) lines.seq[which] = line;
        bool played = false;
        for (int bar = 0; bar < BARS; ++bar) {
            const int degree = d.followChord ? degrees[static_cast<size_t>(bar / 2)] : 0;
            const int* scale = scales[static_cast<size_t>(bar / 2)].data();
            for (int step = 0; step < STEPS; ++step) {
                if (!sounds(part, bar, step)) continue;
                const uint64_t t = s_.sixteenths + static_cast<uint64_t>(bar * STEPS + step);
                const uint64_t phase = t % static_cast<uint64_t>(line.rate);
                const size_t i = static_cast<size_t>(t / static_cast<uint64_t>(line.rate) % static_cast<uint64_t>(line.length));
                if (phase != 0) {
                    if (d.gate && phase == static_cast<uint64_t>(d.gate)) off(u, track, bar, step, inst);
                    continue;
                }
                if (line.step[i] < 0) {
                    off(u, track, bar, step, inst);
                    continue;
                }
                const int note = in_octave(u.key, d.low) + scale_semi(scale, degree + line.step[i]);
                put(u, track, bar, step, playable(note), inst, line.accent[i] ? d.vol + 0x2C : d.vol);
                if (sec.lpfFrom >= 0)
                    fx(u, track, bar, step, 0, FXN_LPF, sec.lpfFrom + (sec.lpfTo - sec.lpfFrom) * progress(bar, step) / 256);
                if (d.delay && step == 14) fx(u, track, bar, step, 1, FXN_DELAY, d.delay);
                played = true;
            }
        }
        if (!played) off(u, track, 0, 0, inst);
    }

    // ── lead: a motif over each chord, or an arpeggio of it ──
    const PartDef& lead = p.parts[P_LEAD];
    bool leadPlayed = false;
    if (lead.loop && sec.play[P_LEAD].on) {
        SeqLine line = lines.lead;
        mutate_line(line, lead, lead.mutate, density, rng);   // no more late in a section: it stays a figure
        if (lead.evolve) lines.lead = line;
        for (int bar = 0; bar < BARS; ++bar) {
            const int degree = lead.followChord ? degrees[static_cast<size_t>(bar / 2)] : 0;
            const int* scale = scales[static_cast<size_t>(bar / 2)].data();
            for (int step = 0; step < STEPS; ++step) {
                if (!sounds(P_LEAD, bar, step)) continue;
                const uint64_t t = s_.sixteenths + static_cast<uint64_t>(bar * STEPS + step);
                const uint64_t phase = t % static_cast<uint64_t>(line.rate);
                const size_t i = static_cast<size_t>(t / static_cast<uint64_t>(line.rate) % static_cast<uint64_t>(line.length));
                if (phase != 0) {
                    if (lead.gate && phase == static_cast<uint64_t>(lead.gate)) off(u, T_LEAD, bar, step, I_LEAD);
                    continue;
                }
                if (line.step[i] < 0 || (sec.leadThin && step % 4 != 0)) {
                    off(u, T_LEAD, bar, step, I_LEAD);
                    continue;
                }
                const int note = in_octave(u.key, lead.low) + scale_semi(scale, degree + line.step[i]);
                put(u, T_LEAD, bar, step, playable(note), I_LEAD, line.accent[i] ? sec.leadVol : sec.leadVol * 3 / 4);
                if (lead.delay) fx(u, T_LEAD, bar, step, 0, FXN_DELAY, lead.delay);
                leadPlayed = true;
            }
        }
    }
    for (int bar = 0; bar < BARS && !lead.loop; ++bar) {
        const int degree = degrees[static_cast<size_t>(bar / 2)];
        const int* scale = scales[static_cast<size_t>(bar / 2)].data();
        for (int step = 0; step < STEPS; ++step) {
            if (!sounds(P_LEAD, bar, step)) continue;
            const int i = (bar % 2) * STEPS + step;
            int d = REST;
            if (lead.arp) {
                static constexpr int TONE[9] = {0, 2, 4, 7, 9, 11, 14, 16, 18};
                const int every = lead.grid;
                if (step % every == 0) {
                    const size_t n = lead.arpShape.size();
                    // Each cycle's motif turns the shape, so two cycles differ.
                    const size_t turn = static_cast<size_t>(m.lead[(bar / 2) * 4] + 1);
                    d = 7 + TONE[lead.arpShape[(static_cast<size_t>(bar * STEPS + step) / static_cast<size_t>(every) + turn) % n]];
                }
            } else {
                if (step % lead.grid == 0) d = m.lead[static_cast<size_t>(i)];
                if (bar >= 4 && i >= 24 && d >= 0) d = 7 + (d + pos + bar) % 5;   // the answer
            }
            if (sec.leadThin && step % 2 != 0) d = REST;
            if (d >= 0 && (step % 4 == 0 || rng.chance(40 + density))) {
                const int note = in_octave(u.key, lead.low) + scale_semi(scale, degree + d);
                put(u, T_LEAD, bar, step, playable(note > 88 ? note - 12 : note), I_LEAD,
                    step % 4 == 0 ? sec.leadVol : sec.leadVol * 3 / 4);
                if (lead.delay) fx(u, T_LEAD, bar, step, 0, FXN_DELAY, lead.delay);
                leadPlayed = true;
            } else if ((lead.gate && i % lead.gate == 0) || (p.chordHarmony && bar % 2 == 0 && step == 0)) {
                off(u, T_LEAD, bar, step, I_LEAD);
            }
        }
    }
    if (!leadPlayed) off(u, T_LEAD, 0, 0, I_LEAD);

    // ── stabs ──
    if (sec.play[P_STAB].on) {
        const PartDef& d = p.parts[P_STAB];
        const std::string* shape = pattern(P_STAB);
        const int offbeat = 2 + 4 * rng.range(4);
        for (int bar = d.every - 1; bar < BARS; bar += d.every)
            for (int step = 0; step < STEPS; ++step) {
                if (!sounds(P_STAB, bar, step)) continue;
                const bool hit = shape ? (*shape)[static_cast<size_t>(step)] != '.' : step == offbeat;
                if (!hit) continue;
                const int chord = bar / 2;
                put(u, T_FX, bar, step, in_octave((u.key + u.chordRoot[chord]) % 12, d.low), I_STAB, d.vol);
                if (d.chord) fx(u, T_FX, bar, step, 0, FXN_CHORD, u.chordType[chord] * 16);
            }
    }

    // ── one crash at a section start ──
    // All 8 tracks are in use. It takes the one that is silent longest from the section's first step:
    // the stab and second-sequence track when free (a section with seq2 has no such track).
    if (sec.crash && pos == 0 && !sec.riser) {
        static constexpr int ORDER[4] = {T_FX, T_LEAD, T_PAD, T_CLAP};
        int track = ORDER[0], free = -1;
        for (int t : ORDER) {
            int step = 0;
            while (step < STEPS && u.cells[t][0][step].note < 0) ++step;
            if (step > free) { free = step; track = t; }
        }
        put(u, track, 0, 0, NOISE_NOTE, I_CRASH, 0x50);
        fx(u, track, 0, 0, 1, FXN_REVERB, 0xC0);
    }
}

// The last bar's fill and ghost notes: what makes two units of one section differ.
void Composer::vary(Unit& u, Rng& rng) const {
    const Profile& p = profile();
    const int hits = rng.between(1, 4);
    if (p.fillSeq) {
        const PartDef& d = p.parts[P_SEQ];
        for (int i = 0; i < hits; ++i) {
            const int step = rng.between(8, 15);
            const int degree = d.degrees[static_cast<size_t>(rng.range(static_cast<int>(d.degrees.size())))];
            const int note = in_octave(u.key, d.low + 12) + scale_semi(u.mode, degree);
            put(u, T_ACID, BARS - 1, step, playable(note), I_ACID, rng.between(0x20, 0x40));
        }
        return;
    }
    // A snare roll covers the last bar, so a fill there changes no note. Bar 4 has only the quarters of
    // the roll: the fill takes its free steps.
    const bool rolled = p.sections[static_cast<size_t>(u.section)].roll && u.unitInSection + 1 == u.sectionUnits;
    if (rolled) {
        static constexpr int FREE[6] = {9, 10, 11, 13, 14, 15};
        for (int i = 0; i < hits; ++i) {
            const int step = FREE[rng.range(6)];
            put(u, T_CLAP, BARS / 2 - 1, step, CLAP_NOTE, I_CLAP, rng.between(0x18, 0x30));
        }
    }
    const bool noise = u.section == BREAKDOWN;
    for (int i = 0; i < hits && !rolled; ++i) {
        const int step = rng.between(8, 15);
        if (noise && p.breakFillHats) put(u, T_HATS, BARS - 1, step, HAT_NOTE, I_HAT, rng.between(0x18, 0x40));
        else if (noise) put(u, T_FX, BARS - 1, step, NOISE_NOTE, I_RISER, rng.between(0x18, 0x40));
        else put(u, T_CLAP, BARS - 1, step, CLAP_NOTE, I_CLAP, rng.between(0x18, 0x48));
    }
    const int ghostBar = rng.range(BARS), ghost = rng.range(STEPS);
    if (u.cells[T_HATS][ghostBar][ghost].note == NOTE_EMPTY)
        put(u, T_HATS, ghostBar, ghost, HAT_NOTE, I_HAT, rng.between(0x14, 0x2C));
}

void Composer::compose(Unit& u, const Controls& c, bool advanceForm, int section) {
    const bool switched = c.profile >= 0 && c.profile != s_.profile &&
                          c.profile < static_cast<int>(profiles().size());
    if (switched) {
        // A new cycle in the new style. The key, the unit count and the history of units stay.
        s_.profile = c.profile;
        const Profile& next = profile();
        Rng r(mix(mix(s_.seed, name_hash(next.name)), 0x20000ULL + s_.unitIndex));
        s_.bpm = r.between(next.bpmLo, next.bpmHi);
        ++s_.cycle;
        begin_cycle();
    }
    const Profile& p = profile();

    u = Unit{};
    const int planned = p.form[static_cast<size_t>(s_.planPos)];
    u.section = section >= 0 ? section : planned;
    // An inserted section that the profile does not have plays like the planned one.
    if (!p.sections[static_cast<size_t>(u.section)].unitsLo) u.section = planned;
    u.formStep = s_.planPos;
    u.unitInSection = advanceForm ? s_.unitInSection : 0;
    u.sectionUnits = advanceForm ? s_.planUnits[static_cast<size_t>(s_.planPos)] : 1;

    u.index = s_.unitIndex;
    u.cycle = s_.cycle;
    u.profile = s_.profile;
    u.bpm = c.bpm ? clampi(c.bpm, p.bpmSetLo, p.bpmSetHi) : s_.bpm;
    u.key = c.key >= 0 ? c.key % 12 : s_.key;
    // A key change for one section. The next section is back in the cycle's key. A set key stays.
    const auto& shift = p.sections[static_cast<size_t>(u.section)].keyShift;
    if (c.key < 0 && !shift.empty())
        u.key = (u.key + shift[mix(mix(s_.seed, name_hash(p.name)), 0x30000ULL + s_.cycle) % shift.size()]) % 12;
    u.mode = c.mode >= 0 ? c.mode % MODES : s_.mode;

    const SectionDef& sec = p.sections[static_cast<size_t>(u.section)];
    u.patch = s_.motifs.patch;
    u.patch.delayWet = static_cast<uint8_t>(sec.delayWet);
    u.patch.reverbWet = static_cast<uint8_t>(sec.reverbWet);
    // Energy and the place in the section open the sequence's filter.
    for (size_t i = 0; i < p.vary.size(); ++i)
        if (p.vary[i].inst == I_ACID && p.vary[i].param == "CUTOFF")
            u.patch.vary[i] = static_cast<uint8_t>(clampi(u.patch.vary[i] + (c.energy - 60) / 2 + u.unitInSection * 4, 0, 255));
    for (int i = 0; i < 4; ++i) {
        const int d = s_.motifs.degree[i];
        const int kind = p.parts[P_PAD].chordKind;
        if (p.chordHarmony) {
            const auto scale = chord_scale(u.mode, d);
            u.chordRoot[i] = static_cast<uint8_t>(scale[static_cast<size_t>(chord_degree(d))]);
            u.chordType[i] = static_cast<uint8_t>(chord_in_scale(scale, chord_degree(d), kind));
        } else {
            u.chordRoot[i] = static_cast<uint8_t>(scale_semi(u.mode, d) % 12);
            u.chordType[i] = static_cast<uint8_t>(pad_chord(u.mode, d, kind));
        }
    }

    const uint64_t recent = std::min<uint64_t>(s_.hashCount, UNIT_HISTORY);
    for (int attempt = 0;; ++attempt) {
        Rng rng(mix(mix(s_.seed, s_.unitIndex), 0x7000ULL + static_cast<uint64_t>(attempt)));
        Lines lines = s_.lines;
        for (auto& t : u.cells)
            for (auto& b : t)
                for (Cell& cell : b) cell = Cell{};
        arrange(u, c, rng, lines);
        vary(u, rng);
        const uint64_t h = note_hash(u);
        bool seen = false;
        for (uint64_t i = 0; i < recent && !seen; ++i) seen = s_.unitHash[i] == h;
        if (!seen || attempt >= 63) {
            if (seen) ++s_.repeatFallbacks;
            s_.unitHash[s_.hashCount % UNIT_HISTORY] = h;
            ++s_.hashCount;
            s_.lines = lines;
            break;
        }
    }

    // After a switch, nothing of the old style holds on: every track has a note or an OFF at once.
    if (switched)
        for (int t = 0; t < TRACKS; ++t)
            if (u.cells[t][0][0].note == NOTE_EMPTY) off(u, t, 0, 0, I_KICK);

    s_.sixteenths += BARS * STEPS;
    ++s_.unitIndex;
    if (advanceForm && ++s_.unitInSection >= s_.planUnits[static_cast<size_t>(s_.planPos)]) skip_section();
}

}  // namespace radio
