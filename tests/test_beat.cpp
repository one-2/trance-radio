// SPDX-License-Identifier: GPL-3.0-or-later
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "../src/core/beat.h"
#include "../src/gen/unit.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

// 120 BPM: a beat is 24000 frames. Blocks of 256, so a hit added at `start` is at start + 128.
static radio::BeatClock clock_with(std::initializer_list<int64_t> hits, int bpm = 120) {
    radio::BeatClock c;
    int step = 0;
    for (const int64_t at : hits) CHECK(c.add(at - 128, 256, step++ % 16, true, bpm));
    return c;
}
static float arc(float part) { return std::sin(3.14159265f * part); }

int main() {
    radio::BeatClock c;
    CHECK(c.opening(0) == 1.0f);                   // no hit: open
    CHECK(!c.add(0, 256, -1, true, 120));          // not playing yet
    CHECK(!c.add(0, 256, 0, false, 120));          // a step with no hit (the kick alone)
    CHECK(c.opening(128) == 1.0f);                 // stays open
    CHECK(c.add(6000, 256, 1, true, 120));
    CHECK(!c.add(6256, 256, 1, true, 120));        // the same step again

    // Evenly spaced beats: one arc from hit to hit, as before.
    c = clock_with({48000, 72000, 96000});
    CHECK(c.opening(48000) == 0.0f && c.opening(72000) == 0.0f && c.opening(96000) == 0.0f);
    for (const int at : {1000, 6000, 12000, 18000, 23000})
        CHECK(near(c.opening(48000 + at), arc(at / 24000.0f)) && near(c.opening(72000 + at), arc(at / 24000.0f)));
    // Before the first hit and after the last: open, and half a beat of the arc next to it.
    CHECK(c.opening(0) == 1.0f);
    CHECK(near(c.opening(48000 - 6000), arc(0.25f)));
    CHECK(near(c.opening(96000 + 6000), arc(0.25f)));
    CHECK(c.opening(96000 + 12000) == 1.0f && c.opening(96000 + 90000) == 1.0f);

    // A gap of 4 beats: open over half a beat, stay open, close just before the next hit.
    c = clock_with({48000, 144000});
    CHECK(near(c.opening(48000 + 6000), arc(0.25f)));
    for (const int at : {12000, 24000, 48000, 72000, 84000}) CHECK(near(c.opening(48000 + at), 1.0f));
    CHECK(near(c.opening(144000 - 6000), arc(0.25f)));
    CHECK(c.opening(144000) == 0.0f);

    // 16ths (6000 frames): fully open between two hits, and closed on each.
    c = clock_with({48000, 54000, 60000});
    for (const int64_t hit : {48000, 54000, 60000}) CHECK(c.opening(hit) == 0.0f && c.opening(hit + 400) == 0.0f);
    CHECK(near(c.opening(51000), 1.0f) && near(c.opening(57000), 1.0f));
    CHECK(near(c.opening(49500), arc(0.25f)));

    // More hits than the ring holds.
    radio::BeatClock many;
    for (int i = 0; i < 1000; ++i) CHECK(many.add(100000 + i * 6000, 256, i % 16, true, 120));
    CHECK(many.opening(100128 + 999 * 6000) == 0.0f);
    CHECK(many.opening(100128 + 800 * 6000) == 0.0f);
    CHECK(many.opening(100128) == 1.0f);           // older than the ring

    // What counts: hats, cymbals and noise that start a note.
    radio::Cell cell;
    for (int inst = 0; inst < radio::INSTRUMENTS; ++inst) {
        cell.note = 60;
        cell.inst = static_cast<uint8_t>(inst);
        const bool counts = inst == radio::I_HAT || inst == radio::I_OPENHAT || inst == radio::I_RISER || inst == radio::I_CRASH;
        CHECK(radio::cymbal_hit(cell) == counts);
        cell.note = radio::NOTE_OFF;
        CHECK(!radio::cymbal_hit(cell));
        cell.note = radio::NOTE_EMPTY;
        CHECK(!radio::cymbal_hit(cell));
    }
    CHECK(radio::station_title("eye-q") == "Eye Q");
    CHECK(radio::station_title("new-one") == "new-one");
    std::printf("%s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
