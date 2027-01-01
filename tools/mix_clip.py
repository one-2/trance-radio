#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes 30 s of a station around its first drop, as the player gives it (16 bits, not normalised).
usage: mix_clip.py build/trance-radio build/mix-render STATION OUT.wav [SEED]"""
import os
import subprocess
import sys
import tempfile
import wave

RATE, LEAD_IN, LENGTH = 48000, 5, 30

player, render, station, out = sys.argv[1:5]
seed = sys.argv[5] if len(sys.argv) > 5 else "1"
with tempfile.TemporaryDirectory() as d:
    log = os.path.join(d, "log")
    subprocess.run([render, station, seed, "0", "240", os.devnull, log], check=True)
    marks = [ln.split() for ln in open(log).read().split("\n")[1:] if ln]
start = next((int(at) for at, name in marks if name == "drop"), 60 * RATE) - LEAD_IN * RATE
start = max(start, 0)
p = subprocess.Popen([player, "--profile", station, "--seed", seed, "--seconds", str(start // RATE + LENGTH + 2),
                      "--no-socket"], stdout=subprocess.PIPE)
left = start * 4
while left:
    left -= len(p.stdout.read(min(left, 1 << 20)))
data = p.stdout.read(LENGTH * RATE * 4)
p.stdout.read()
if p.wait():
    sys.exit("the player failed")
with wave.open(out, "wb") as w:
    w.setnchannels(2)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(data)
print("%s: %d s from %.1f s" % (out, len(data) // (RATE * 4), start / RATE))
