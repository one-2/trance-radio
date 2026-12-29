// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The generator. Integer arithmetic only: the same seed and the same controls give the same units on
// every platform. The state is a plain value: copy it to try a unit again.
#include <array>
#include <cstdint>

#include "unit.h"

namespace radio {

struct Controls {
    int bpm     = 0;    // 0 = automatic
    int key     = -1;   // -1 = automatic
    int mode    = -1;   // -1 = automatic
    int energy  = 60;   // 0-100
    int density = 55;   // 0-100
};

// splitmix64
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed) {}
    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    int range(int n) { return static_cast<int>(next() % static_cast<uint64_t>(n)); }   // 0..n-1
    int between(int lo, int hi) { return lo + range(hi - lo + 1); }
    bool chance(int percent) { return range(100) < percent; }
};

constexpr int UNIT_HISTORY  = 2048;   // no two generated units in this window have the same notes
constexpr int MOTIF_HISTORY = 64;     // each cycle's lead motif differs from this many before it
constexpr int MOTIF_STEPS   = 32;
constexpr int MOTIF_DISTANCE = 6;     // …in at least this many of its steps
constexpr int8_t REST = -1;

struct Motifs {
    uint8_t degree[4] = {0, 5, 2, 6};        // chord progression, scale degrees
    uint8_t bassSteps = 0x0E;                // which of the 4 steps of a beat play the bass
    uint8_t bassOctave = 0;                  // beats 0-7 of two bars that jump an octave
    std::array<int8_t, 16> acid{};           // scale steps above the chord root, or REST
    std::array<uint8_t, 16> acidAccent{};
    std::array<int8_t, MOTIF_STEPS> lead{};  // scale steps above the chord root, or REST
    Patch patch;
};

struct ComposerState {
    uint64_t seed = 1;
    uint64_t unitIndex = 0;
    uint32_t cycle = 0;
    int      planLen = 0;
    int      planPos = 0;
    int      unitInSection = 0;
    std::array<uint8_t, 8> planSection{};
    std::array<uint8_t, 8> planUnits{};
    int      key = 9;
    int      mode = MINOR;
    int      bpm = 138;
    Motifs   motifs;
    std::array<std::array<int8_t, MOTIF_STEPS>, MOTIF_HISTORY> leadHistory{};
    uint32_t leadCount = 0;
    std::array<uint64_t, UNIT_HISTORY> unitHash{};
    uint64_t hashCount = 0;
    uint64_t repeatFallbacks = 0;   // units that stayed equal to an earlier one after every retry
};

// Hash of what plays: hits and pitches relative to the key, so a transposed copy counts as a copy.
uint64_t note_hash(const Unit& u);

class Composer {
  public:
    explicit Composer(uint64_t seed);

    // Fills `out` with the next unit. `advanceForm` false keeps the place in the form: the caller
    // inserts a unit of its own, in section `section` (else pass -1).
    void compose(Unit& out, const Controls& c, bool advanceForm = true, int section = -1);

    // The next compose() starts the next section.
    void skip_section();

    const ComposerState& state() const { return s_; }

  private:
    void begin_cycle();
    void arrange(Unit& u, const Controls& c, Rng& rng, int section, int pos, int len) const;
    void vary(Unit& u, Rng& rng) const;
    ComposerState s_;
};

}  // namespace radio
