// SPDX-License-Identifier: GPL-3.0-or-later
// Generator tests: determinism, ranges, no repeat within a stated horizon, form, controls, and the
// same per profile; that the profiles differ; that switching between them works.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../src/gen/composer.h"

using namespace radio;

static int failures = 0;
#define CHECK(cond, what)                                                                          \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            if (++failures <= 20) std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, what);        \
        }                                                                                          \
    } while (0)

static bool same(const Unit& a, const Unit& b) {
    return a.index == b.index && a.section == b.section && a.bpm == b.bpm && a.key == b.key && a.mode == b.mode &&
           std::memcmp(a.cells, b.cells, sizeof a.cells) == 0 && std::memcmp(&a.patch, &b.patch, sizeof a.patch) == 0;
}

// Independent of the generator's own hash: the notes as text, pitches relative to the key.
static std::string content(const Unit& u) {
    std::string s;
    for (int t = 0; t < TRACKS; ++t)
        for (int b = 0; b < BARS; ++b)
            for (int st = 0; st < STEPS; ++st) {
                const Cell& c = u.cells[t][b][st];
                int n = c.note;
                if (n >= 0 && t >= T_BASS && c.inst != I_RISER && c.inst != I_CRASH) n = n - u.key + 128;
                s += std::to_string(n) + "." + std::to_string(c.inst) + " ";
            }
    return s;
}

static void determinism() {
    Composer a(42), b(42), c(43);
    auto x = std::make_unique<Unit>(), y = std::make_unique<Unit>(), z = std::make_unique<Unit>();
    Controls k;
    int differ = 0;
    for (int i = 0; i < 2000; ++i) {
        a.compose(*x, k);
        b.compose(*y, k);
        c.compose(*z, k);
        CHECK(same(*x, *y), "same seed, same units");
        differ += !same(*x, *z);
    }
    CHECK(differ > 1990, "another seed, other units");
    // A copy taken before a unit composes it again.
    Composer copy = a;
    a.compose(*x, k);
    copy.compose(*y, k);
    CHECK(same(*x, *y), "a snapshot replays");
}

// 24 hours at the fastest tempo: 8 bars at 145 BPM are 13.2 s.
static void long_run(uint64_t seed) {
    constexpr int UNITS = 24 * 3600 * 145 / (60 * 32) + 1;
    Composer comp(seed);
    auto u = std::make_unique<Unit>();
    Controls k;
    std::vector<std::string> window(UNIT_HISTORY);
    std::map<std::string, int> live;
    std::vector<std::vector<int8_t>> leads;
    std::set<int> keysIn3h;
    std::set<std::string> progressions;
    int lastSection = -1, lastBpm = 0;
    uint32_t lastCycle = 0xFFFFFFFF;
    for (int i = 0; i < UNITS; ++i) {
        // The motifs this unit is composed from: compose() may begin the next cycle before it returns.
        const Motifs used = comp.state().motifs;
        comp.compose(*u, k);
        CHECK(u->bpm >= 132 && u->bpm <= 142, "the default's tempo stays in 132-142");
        CHECK(u->key >= 0 && u->key < 12 && u->mode >= 0 && u->mode < MODES, "key");
        CHECK(u->section >= 0 && u->section < SECTIONS, "section");
        for (int t = 0; t < TRACKS; ++t)
            for (int b = 0; b < BARS; ++b)
                for (int s = 0; s < STEPS; ++s) {
                    const Cell& c = u->cells[t][b][s];
                    CHECK(c.note >= NOTE_OFF && c.inst < INSTRUMENTS && c.vol >= 1 && c.vol <= 0x7F, "cell range");
                    CHECK(c.fx[0] <= FXN_DELAY && c.fx[1] <= FXN_DELAY, "fx");
                    if (c.note >= 0 && (t == T_BASS || t == T_ACID || t == T_LEAD || t == T_PAD))
                        CHECK(c.note >= 24 && c.note <= 96, "pitch range");
                }

        // No repeat: none of the last UNIT_HISTORY units has these notes.
        const std::string text = content(*u);
        CHECK(live[text] == 0, "no repeated unit within the horizon");
        std::string& slot = window[i % UNIT_HISTORY];
        if (!slot.empty() && --live[slot] == 0) live.erase(slot);
        slot = text;
        ++live[text];

        // Form.
        if (u->unitInSection == 0) {
            const bool ok = lastSection < 0 ? u->section == INTRO
                            : lastSection == INTRO ? u->section == BUILD
                            : lastSection == BUILD ? u->section == DROP
                            : lastSection == BREAKDOWN ? u->section == BUILD
                            : u->section == BREAKDOWN || u->section == INTRO;
            CHECK(ok, "section order");
            lastSection = u->section;
        } else {
            CHECK(u->section == lastSection, "a section keeps its kind");
        }
        // Kick in every beat of intro and drop, none in a breakdown.
        for (int b = 0; b < BARS; ++b)
            for (int beat = 0; beat < 4; ++beat) {
                const bool kick = u->cells[T_KICK][b][beat * 4].note >= 0;
                if (u->section == INTRO || u->section == DROP) CHECK(kick, "four on the floor");
                if (u->section == BREAKDOWN) CHECK(!kick, "no kick in a breakdown");
            }
        if (u->cycle != lastCycle) {
            const std::vector<int8_t> l(used.lead.begin(), used.lead.end());
            const size_t from = leads.size() > MOTIF_HISTORY ? leads.size() - MOTIF_HISTORY : 0;
            for (size_t j = from; j < leads.size(); ++j) {
                int d = 0;
                for (int s = 0; s < MOTIF_STEPS; ++s) d += leads[j][s] != l[s];
                CHECK(d >= MOTIF_DISTANCE, "a new lead motif each cycle");
            }
            leads.push_back(l);
            progressions.insert(std::string(reinterpret_cast<const char*>(used.degree), 4));
            if (lastBpm) CHECK(u->bpm - lastBpm <= 2 && lastBpm - u->bpm <= 2, "tempo moves slowly");
            lastBpm = u->bpm;
            lastCycle = u->cycle;
        }
        if (i < UNITS / 8) keysIn3h.insert(u->key);
    }
    CHECK(comp.state().repeatFallbacks == 0, "no fallback repeat");
    CHECK(keysIn3h.size() >= 4, "keys change over hours");
    CHECK(progressions.size() >= 6, "progressions vary");
    std::printf("seed %llu: %d units, %zu cycles, %zu keys in 3 h, %zu progressions\n",
                static_cast<unsigned long long>(seed), UNITS, leads.size(), keysIn3h.size(), progressions.size());
}

static int notes(const Unit& u) {
    int n = 0;
    for (const auto& t : u.cells)
        for (const auto& b : t)
            for (const Cell& c : b) n += c.note >= 0;
    return n;
}

static void controls() {
    auto u = std::make_unique<Unit>();
    Controls k;
    k.bpm = 144;
    k.key = 4;
    k.mode = PHRYGIAN;
    Composer c(5);
    for (int i = 0; i < 100; ++i) {
        c.compose(*u, k);
        CHECK(u->bpm == 144 && u->key == 4 && u->mode == PHRYGIAN, "overrides hold");
    }
    Controls low, high;
    low.energy = low.density = 0;
    high.energy = high.density = 100;
    Composer a(9), b(9);
    long quiet = 0, busy = 0;
    for (int i = 0; i < 200; ++i) {
        a.compose(*u, low);
        quiet += notes(*u);
        b.compose(*u, high);
        busy += notes(*u);
    }
    CHECK(busy > quiet * 5 / 4, "energy and density add notes");
    Composer s(3);
    s.compose(*u, Controls{});
    s.skip_section();
    s.compose(*u, Controls{});
    CHECK(u->section == BUILD && u->unitInSection == 0, "skip goes to the next section");
    const int planPos = s.state().planPos;
    s.compose(*u, Controls{}, false, BREAKDOWN);
    CHECK(u->section == BREAKDOWN && s.state().planPos == planPos, "an inserted unit keeps the place");
}

// ── profiles ──

static void reader() {
    const auto& all = profiles();
    CHECK(all.size() == 18, "eighteen profiles");
    CHECK(!all.empty() && all[0].name == "radio", "the first profile is the default");
    for (size_t i = 0; i < all.size(); ++i) CHECK(find_profile(all[i].name) == static_cast<int>(i), "names are unique");
    CHECK(find_profile("nothing") == -1, "an unknown name");
    // Where the originals are. No page was found for Capricorn.
    for (const Profile& d : all)
        CHECK(d.link.empty() == (d.name == "radio" || d.name == "capricorn"), "a link for each station with a page");
    Profile p;
    std::string error;
    const char* bad[] = {"", "name = x\n", "nonsense\n", "[inst tuba]\n", "[part kick]\npattern = x...\n",
                         "bpm = 140 130\n", "modes = funk:10\n", "[section drop]\nplay = kick@soon\n",
                         "[vary]\nseq = 10 20\n", "chords = 0 1 2\n", "[inst bass]\nvolume = 100\n",
                         "chords = 0 1 2 b3\n", "chords = 0 1 2 7M\n", "harmony = modal\n",
                         "[section drop]\nkey_shift = 12\n", "link = http://x\n", "link = https://a b\n"};
    for (const char* text : bad) CHECK(!parse_profile(text, p, error) && !error.empty(), "a wrong file is refused");
}

static void per_profile(int profile) {
    const Profile& def = profiles()[static_cast<size_t>(profile)];
    Composer a(42, profile), b(42, profile), other(43, profile);
    auto u = std::make_unique<Unit>(), v = std::make_unique<Unit>(), w = std::make_unique<Unit>();
    Controls k;
    bool kickAnywhere = false;
    for (int sec : def.form) kickAnywhere = kickAnywhere || def.sections[static_cast<size_t>(sec)].play[P_KICK].on;

    std::vector<std::string> window(UNIT_HISTORY);
    std::map<std::string, int> live;
    int differ = 0, step = 0, inSection = 0, units = 1, sequencePairs = 0, sequenceChanged = 0;
    std::string lastSequence;
    constexpr int N = 3000;   // more than the horizon
    for (int i = 0; i < N; ++i) {
        a.compose(*u, k);
        b.compose(*v, k);
        other.compose(*w, k);
        CHECK(same(*u, *v), "same seed, same units");
        differ += !same(*u, *w);
        CHECK(u->profile == profile, "the unit says its profile");
        CHECK(u->bpm >= def.bpmLo && u->bpm <= def.bpmHi, "tempo in the stated range");
        CHECK(def.modeWeight[static_cast<size_t>(u->mode)] > 0, "a mode the profile names");

        // The form: the profile's sections in its order, each as long as it states.
        if (u->unitInSection == 0) {
            CHECK(i == 0 || inSection == units, "the last section was complete");
            CHECK(u->formStep == (i == 0 ? 0 : (step + 1) % static_cast<int>(def.form.size())), "sections in order");
            step = u->formStep;
            units = u->sectionUnits;
            inSection = 0;
        }
        CHECK(u->unitInSection == inSection && u->formStep == step, "units of a section in order");
        ++inSection;
        CHECK(u->section == def.form[static_cast<size_t>(u->formStep)], "the section of the form");
        const SectionDef& sec = def.sections[static_cast<size_t>(u->section)];
        CHECK(u->sectionUnits >= sec.unitsLo && u->sectionUnits <= sec.unitsHi, "section length in the stated range");

        // One crash where the profile asks for it, in a section with a second sequence too.
        int crashes = 0;
        for (int t = 0; t < TRACKS; ++t) crashes += u->cells[t][0][0].note >= 0 && u->cells[t][0][0].inst == I_CRASH;
        CHECK(crashes == (sec.crash && !sec.riser && u->unitInSection == 0), "a crash at the section's start");

        int kicks = 0;
        for (int t = 0; t < TRACKS; ++t)
            for (int bar = 0; bar < BARS; ++bar)
                for (int s = 0; s < STEPS; ++s) {
                    const Cell& c = u->cells[t][bar][s];
                    CHECK(c.note >= NOTE_OFF && c.inst < INSTRUMENTS && c.vol >= 1 && c.vol <= 0x7F, "cell range");
                    CHECK(c.fx[0] <= FXN_DELAY && c.fx[1] <= FXN_DELAY, "fx");
                    if (c.note >= 0 && t >= T_BASS && c.inst != I_RISER && c.inst != I_CRASH) CHECK(c.note >= 24 && c.note <= 96, "pitch range");
                    if (t == T_KICK) kicks += c.note >= 0;
                }
        if (!sec.play[P_KICK].on) CHECK(kicks == 0, "no kick where the profile has none");
        if (!kickAnywhere) CHECK(kicks == 0, "a profile without drums");

        const std::string text = content(*u);
        CHECK(live[text] == 0, "no repeated unit within the horizon");
        std::string& slot = window[static_cast<size_t>(i % UNIT_HISTORY)];
        if (!slot.empty() && --live[slot] == 0) live.erase(slot);
        slot = text;
        ++live[text];

        std::string sequence;
        for (int bar = 0; bar < BARS; ++bar)
            for (int s = 0; s < STEPS; ++s) sequence += std::to_string(u->cells[T_ACID][bar][s].note) + " ";
        if (u->unitInSection > 0 && sec.play[P_SEQ].on) {
            ++sequencePairs;
            sequenceChanged += sequence != lastSequence;
        }
        lastSequence = sequence;
    }
    CHECK(differ > N - 10, "another seed, other units");
    CHECK(a.state().repeatFallbacks == 0, "no fallback repeat");
    // Long evolving sequences: inside a section, one unit's sequence is rarely the last one's.
    if (def.parts[P_SEQ].evolve) CHECK(sequenceChanged * 10 >= sequencePairs * 9, "the sequence keeps changing");
    std::printf("%-16s %d units, sequence changed in %d of %d\n", def.name.c_str(), N, sequenceChanged, sequencePairs);
}

// ── chord harmony ──

// Pitch classes above the key that fit while chord `i` of a unit sounds: natural minor, where each
// chord tone outside it takes the place of its natural neighbour (G# for G, F# for F, C# for C, Bb for B).
static std::set<int> fitting(const Unit& u, int i) {
    static const std::vector<int> TONES[13] = {{0, 4, 7},     {0, 3, 7},     {0, 2, 7},     {0, 5, 7},     {0, 3, 6},
                                               {0, 4, 8},     {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 4, 7, 10}, {0, 4, 7, 9},
                                               {0, 3, 7, 9},  {0, 4, 7, 14}, {0, 3, 7, 14}};
    std::set<int> s{0, 2, 3, 5, 7, 8, 10};
    for (int t = 0; t < 3; ++t) {
        const int pc = (u.chordRoot[i] + TONES[u.chordType[i]][static_cast<size_t>(t)]) % 12;
        if (pc == 11) s.erase(10);
        if (pc == 9) s.erase(8);
        if (pc == 4) s.erase(3);
        if (pc == 1) s.erase(2);
        s.insert(pc);
    }
    // Every tone of the chord, the colours too, must be in that scale.
    for (int interval : TONES[u.chordType[i]])
        if (!s.count((u.chordRoot[i] + interval) % 12)) return {};
    return s;
}

static void chord_harmony() {
    auto u = std::make_unique<Unit>();
    Controls k;
    int tested = 0;
    for (int profile = 0; profile < static_cast<int>(profiles().size()); ++profile) {
        const Profile& def = profiles()[static_cast<size_t>(profile)];
        if (!def.chordHarmony) continue;
        ++tested;
        long units = 0, outsideChord = 0, shifted = 0, notes = 0;
        std::set<std::string> progressions;
        for (uint64_t seed = 1; seed <= 300; ++seed) {
            Composer c(seed, profile);
            for (int i = 0; i < 200; ++i, ++units) {
                const int home = c.state().key;
                const uint32_t cycle = c.state().cycle;
                c.compose(*u, k);
                CHECK(u->cycle == cycle, "a unit belongs to the cycle that was current");
                CHECK(u->mode == MINOR, "minor is the home");
                CHECK(u->chordRoot[0] == 0 && (u->chordType[0] == 1 || u->chordType[0] == 7 || u->chordType[0] == 12),
                      "a progression starts on the minor tonic");
                CHECK((u->key != home) == (u->section == BREAKDOWN), "the breakdown, and only it, changes key");
                shifted += u->key != home;
                bool outside = false;
                std::string prog;
                for (int ch = 0; ch < 4; ++ch) {
                    prog += std::to_string(u->chordRoot[ch]) + "." + std::to_string(u->chordType[ch]) + " ";
                    const std::set<int> fit = fitting(*u, ch);
                    CHECK(!fit.empty(), "the chord's colour fits its scale");
                    for (int pc : fit) outside = outside || !std::set<int>{0, 2, 3, 5, 7, 8, 10}.count(pc);
                    for (int bar = 2 * ch; bar < 2 * ch + 2; ++bar)
                        for (int t = T_BASS; t < TRACKS; ++t)
                            for (int s = 0; s < STEPS; ++s) {
                                const Cell& cell = u->cells[t][bar][s];
                                if (cell.note < 0 || cell.inst == I_RISER || cell.inst == I_CRASH) continue;
                                ++notes;
                                CHECK(fit.count((cell.note - u->key + 120) % 12), "a note fits the chord and the key");
                                if (t == T_PAD || cell.fx[0] == FXN_CHORD)
                                    CHECK((cell.note - u->key + 120) % 12 == u->chordRoot[ch], "pad and stab on the chord's root");
                            }
                }
                outsideChord += outside;
                progressions.insert(prog);
            }
        }
        CHECK(outsideChord * 3 >= units, "at least a third of the units leave the key in a chord");
        CHECK(progressions.size() >= 5, "several progressions");
        std::printf("%-16s 300 seeds, %ld units, %ld notes checked, outside chord in %ld, other key in %ld, %zu progressions\n",
                    def.name.c_str(), units, notes, outsideChord, shifted, progressions.size());
        // A set key stays, in the breakdown too.
        Controls fixed;
        fixed.key = 4;
        Composer c(5, profile);
        for (int i = 0; i < 200; ++i) {
            c.compose(*u, fixed);
            CHECK(u->key == 4, "a set key stays");
        }
    }
    CHECK(tested == 3, "three profiles use chord harmony");
}

// Numbers measured on the generated units, one set per profile.
struct Feature {
    const char* what;
    double step;   // two profiles differ in this feature when their values are this far apart
};
static const Feature FEATURES[] = {
    {"bpm", 3},          {"kick/bar", 1},     {"clap/bar", 1},      {"hats/bar", 1},    {"bass/bar", 1},
    {"seq/bar", 1},      {"pad/bar", 1},      {"lead/bar", 1},      {"fx/bar", 0.5},    {"no-kick share", 0.2},
    {"chord roots", 0.6}, {"phrygian share", 0.2}, {"major share", 0.2}, {"harmonic share", 0.2},
    {"seventh+colour share", 0.4}, {"lead pitch", 4}, {"seq pitch", 4}};
constexpr int NFEATURES = sizeof FEATURES / sizeof FEATURES[0];

static std::vector<double> measure(int profile) {
    std::vector<double> f(NFEATURES, 0);
    double leadSum = 0, seqSum = 0;
    long leadN = 0, seqN = 0, n = 0;
    auto u = std::make_unique<Unit>();
    Controls k;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        Composer c(seed, profile);
        for (int i = 0; i < 200; ++i, ++n) {
            c.compose(*u, k);
            f[0] += u->bpm;
            int kicks = 0;
            for (int t = 0; t < TRACKS; ++t)
                for (int bar = 0; bar < BARS; ++bar)
                    for (int s = 0; s < STEPS; ++s) {
                        const int note = u->cells[t][bar][s].note;
                        if (note < 0) continue;
                        f[static_cast<size_t>(1 + t)] += 1.0 / BARS;
                        kicks += t == T_KICK;
                        if (t == T_LEAD) { leadSum += note; ++leadN; }
                        if (t == T_ACID) { seqSum += note; ++seqN; }
                    }
            f[9] += kicks == 0;
            f[10] += static_cast<double>(std::set<int>(u->chordRoot, u->chordRoot + 4).size());
            f[11] += u->mode == PHRYGIAN;
            f[12] += u->mode == MAJOR;
            f[13] += u->mode == HARMONIC_MINOR;
            f[14] += u->chordType[0] > 1;
        }
    }
    for (int i = 0; i < 15; ++i) f[static_cast<size_t>(i)] /= static_cast<double>(n);
    f[15] = leadN ? leadSum / static_cast<double>(leadN) : 0;
    f[16] = seqN ? seqSum / static_cast<double>(seqN) : 0;
    return f;
}

static void profiles_differ() {
    const int n = static_cast<int>(profiles().size());
    std::vector<std::vector<double>> m;
    for (int p = 0; p < n; ++p) m.push_back(measure(p));
    for (int i = 0; i < NFEATURES; ++i) {
        std::printf("%-22s", FEATURES[i].what);
        for (int p = 0; p < n; ++p) std::printf(" %8.2f", m[static_cast<size_t>(p)][static_cast<size_t>(i)]);
        std::printf("\n");
    }
    for (int a = 0; a < n; ++a)
        for (int b = a + 1; b < n; ++b) {
            int apart = 0;
            for (int i = 0; i < NFEATURES; ++i)
                apart += std::fabs(m[static_cast<size_t>(a)][static_cast<size_t>(i)] - m[static_cast<size_t>(b)][static_cast<size_t>(i)]) >=
                         FEATURES[i].step;
            std::printf("%s / %s: %d features apart\n", profiles()[static_cast<size_t>(a)].name.c_str(),
                        profiles()[static_cast<size_t>(b)].name.c_str(), apart);
            CHECK(apart >= 3, "two profiles differ in at least 3 measured features");
        }
}

static void switching() {
    const int n = static_cast<int>(profiles().size());
    Composer a(7), b(7);
    auto u = std::make_unique<Unit>(), v = std::make_unique<Unit>();
    Controls k;
    std::set<std::string> seen;
    for (int i = 0; i < 300; ++i) {
        const int before = a.state().profile;
        // Every third unit another profile, each one in turn.
        if (i % 3 == 0) k.profile = (i / 3) % n;
        Composer snapshot = a;
        a.compose(*u, k);
        b.compose(*v, k);
        CHECK(same(*u, *v), "switching is deterministic");
        snapshot.compose(*v, k);
        CHECK(same(*u, *v), "a snapshot replays a switch");
        const Profile& def = profiles()[static_cast<size_t>(u->profile)];
        CHECK(k.profile < 0 || u->profile == k.profile, "the new profile plays at once");
        CHECK(u->bpm >= def.bpmLo && u->bpm <= def.bpmHi, "its tempo");
        if (u->profile != before) {
            CHECK(u->formStep == 0 && u->unitInSection == 0, "a switch starts the new form");
            bool sound = false;
            for (int t = 0; t < TRACKS; ++t) {
                CHECK(u->cells[t][0][0].note != NOTE_EMPTY, "every track has a note or an off at the switch");
                for (int s = 0; s < 4; ++s) sound = sound || u->cells[t][0][s].note >= 0;
            }
            CHECK(sound, "a note in the first beat: no gap");
        }
        CHECK(seen.insert(content(*u)).second, "no repeated unit across switches");
    }
}

int main() {
    reader();
    for (int p = 0; p < static_cast<int>(profiles().size()); ++p) per_profile(p);
    profiles_differ();
    chord_harmony();
    switching();
    determinism();
    long_run(1);
    long_run(0xDEADBEEF);
    controls();
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
