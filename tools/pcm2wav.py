#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""usage: trance-radio --seconds 180 --no-socket | python3 tools/pcm2wav.py out.wav"""
import sys
import wave

with wave.open(sys.argv[1], "wb") as w:
    w.setnchannels(2)
    w.setsampwidth(2)
    w.setframerate(48000)
    while True:
        data = sys.stdin.buffer.read(1 << 16)
        if not data:
            break
        w.writeframesraw(data)
