// SPDX-License-Identifier: GPL-3.0-or-later
// Generator tests: determinism, ranges, no repeat within a stated horizon, form, controls.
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
                if (n >= 0 && t >= T_BASS && t <= T_LEAD) n = n - u.key + 128;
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
        CHECK(u->bpm >= MIN_BPM && u->bpm <= MAX_BPM, "bpm in 130-145");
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
    CHECK(progressions.size() >= 20, "progressions vary");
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

int main() {
    determinism();
    long_run(1);
    long_run(0xDEADBEEF);
    controls();
    std::printf("%s (%d failures)\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
