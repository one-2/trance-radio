#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Judges the player's stats file after a long render.
usage: check_stats.py STATS SECONDS [WARMUP_SECONDS [MIN_RMS]]"""
import json
import sys

rows = [json.loads(line) for line in open(sys.argv[1])]
want = int(sys.argv[2])
warmup = int(sys.argv[3]) if len(sys.argv) > 3 else 600
min_rms = float(sys.argv[4]) if len(sys.argv) > 4 else 0.02
final = rows[-1]
failures = []


def check(cond, what):
    print(("ok:   " if cond else "FAIL: ") + what)
    if not cond:
        failures.append(what)


after = [r for r in rows if r["audio_s"] >= warmup]
rss = [r["rss_kb"] for r in after]
check(final["final"] and final["audio_s"] >= want - 1, "rendered %d s of %d" % (final["audio_s"], want))
check(final["wall_s"] < final["audio_s"], "faster than real time: %.1f s wall" % final["wall_s"])
check(len(rss) > 10, "%d memory samples after %d s" % (len(rss), warmup))
if rss:
    check(max(rss) - rss[0] <= 8192, "memory flat: %d kB at %d s, max %d kB, end %d kB" % (rss[0], warmup, max(rss), rss[-1]))
    check(max(rss) < 512 * 1024, "memory under 512 MB")
    grown = final["audio_allocs"] - after[0]["audio_allocs"]
    check(grown == 0, "audio code allocates nothing after %d s (%d, %d before)" % (warmup, grown, after[0]["audio_allocs"]))
check(final["units"] >= want // 24, "%d units of 8 bars started" % final["units"])
check(final["rms"] > min_rms, "not silent: rms %.4f" % final["rms"])
check(final["longest_silence_s"] <= 3, "longest silence %d s" % final["longest_silence_s"])
share = final["clipped"] / final["samples"]
check(share < 0.001, "clipped share %.6f (limit 0.001)" % share)
check(final["non_finite"] == 0, "no NaN or infinity")
check(final["invalid_cells"] == 0, "song data valid")
check(final["repeat_fallbacks"] == 0, "no repeated unit")
sys.exit(1 if failures else 0)
