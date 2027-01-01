// SPDX-License-Identifier: GPL-3.0-or-later
#include <cmath>
#include <cstdio>

#include "../src/core/beat.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)
static bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

int main() {
    radio::BeatClock c;
    CHECK(c.opening(0) == 1.0f);                  // no beat: open
    CHECK(!c.add(0, 256, -1, 120));               // not playing yet
    CHECK(c.add(1000, 256, 0, 120));              // beat at 1128
    CHECK(!c.add(1256, 256, 3, 120));
    CHECK(c.opening(1127) == 1.0f);               // before the first beat
    CHECK(near(c.opening(1128), 0.0f));           // on the beat they meet
    CHECK(near(c.opening(1128 + 12000), 1.0f));   // half of 24000 frames (120 BPM)
    CHECK(c.opening(1128 + 30000) == 0.0f);       // overdue: stay closed
    CHECK(c.add(31000, 256, 4, 120));             // the next beat came late, at 31128
    CHECK(near(c.opening(1128 + 15000), 1.0f));   // the recorded beat wins over the tempo
    CHECK(near(c.opening(31128), 0.0f));
    CHECK(near(c.opening(31128 + 10000), std::sin(3.14159265f * 10000 / 24000)));
    // Step 15 of one unit, then step 0 of the next: a beat. More beats than the ring holds.
    for (int i = 0; i < 200; ++i) CHECK(c.add(100000 + i * 20000, 256, (i % 4) * 4 + (i % 2), 144));
    CHECK(near(c.opening(100128 + 199 * 20000), 0.0f));
    CHECK(near(c.opening(100128 + 150 * 20000 + 10000), 1.0f));
    CHECK(c.opening(100128) == 1.0f);             // older than the ring
    CHECK(radio::station_title("eye-q") == "Eye Q style");
    CHECK(radio::station_title("new-one") == "new-one");
    std::printf("%s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
