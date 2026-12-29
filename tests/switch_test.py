#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Switches the profile of a running player, through all of them, and listens for gaps.
usage: switch_test.py PLAYER WORKDIR

The player renders as fast as this script reads its output, so the test counts audio time, not clock
time. A gap is half a second of audio under -60 dBFS."""
import array
import json
import math
import os
import select
import socket
import subprocess
import sys
import time

player_bin, work = sys.argv[1:3]
os.makedirs(work, exist_ok=True)
sock_path = os.path.join(work, "s.sock")
stats = os.path.join(work, "switch-stats.jsonl")
RATE = 48000
WINDOW = RATE // 2 * 4   # half a second of 16-bit stereo, in bytes

player = subprocess.Popen([player_bin, "--seed", "5", "--socket", sock_path, "--save-dir", work, "--stats", stats],
                          stdout=subprocess.PIPE)
pcm = player.stdout.fileno()
pending = b""
windows = 0
quietest = 1.0
control = None
replies = b""


def listen(data):
    global pending, windows, quietest
    pending += data
    while len(pending) >= WINDOW:
        samples = array.array("h", pending[:WINDOW])
        pending = pending[WINDOW:]
        rms = math.sqrt(sum(x * x for x in samples) / len(samples)) / 32768
        windows += 1
        if windows > 4:   # the first two seconds: the attack of the first notes
            quietest = min(quietest, rms)
            assert rms > 0.001, "a gap at %.1f s of audio (rms %.5f)" % (windows / 2, rms)


def pump(want_reply=False):
    """Reads audio; also a reply line when asked. Returns the reply, else None."""
    global replies
    ready, _, _ = select.select([pcm, control] if want_reply else [pcm], [], [], 30)
    assert ready, "the player stopped"
    if pcm in ready:
        data = os.read(pcm, 1 << 16)
        assert data, "the player ended"
        listen(data)
    if want_reply and control in ready:
        data = control.recv(65536)
        assert data, "the control socket closed"
        replies += data
    if b"\n" in replies:
        line, replies = replies.split(b"\n", 1)
        return json.loads(line)
    return None


def ask(**request):
    control.sendall(json.dumps(request).encode() + b"\n")
    end = time.time() + 30
    while time.time() < end:
        reply = pump(want_reply=True)
        if reply is not None:
            return reply
    raise AssertionError("no reply to %r" % request)


def play(seconds):
    until = windows + int(seconds * 2)
    while windows < until:
        pump()


try:
    end = time.time() + 30
    while control is None:
        pump()
        try:
            s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            s.connect(sock_path)
            control = s
        except OSError:
            s.close()
            assert time.time() < end, "no control socket"
    names = [p["name"] for p in ask(cmd="get_profiles")["profiles"]]
    play(5)
    for name in names[1:] + names[:1]:
        assert ask(cmd="set_profile", name=name)["ok"], name
        start = windows
        while True:
            state = ask(cmd="get_state")
            if state["profile"] == name:
                break
            assert windows - start < 120 * 2, "no switch to %s within 120 s of audio" % name
            play(1)
        waited = (windows - start) / 2
        play(30)   # past the next unit of the new style
        state = ask(cmd="get_state")
        listed = ask(cmd="get_profiles")
        lo, hi = next(p["bpm"] for p in listed["profiles"] if p["name"] == name)
        assert listed["playing"] == name and lo <= state["bpm"] <= hi, state
        saved = ask(cmd="save_bars", bars=256, name="after-" + name)
        assert saved["ok"] and saved["bars"] >= 8, saved
        print("ok: %s after %.1f s of audio, %d BPM, %s" % (name, waited, state["bpm"], state["key"]), flush=True)
    # A switch that is taken back before it starts changes nothing.
    now = ask(cmd="get_state")["profile"]
    ask(cmd="set_profile", name="tdj")
    ask(cmd="set_profile", name=now)
    play(30)
    assert ask(cmd="get_state")["profile"] == now
finally:
    player.terminate()
    # Keep reading, so that a blocked write ends.
    while os.read(pcm, 1 << 16):
        pass
    player.wait(timeout=30)

with open(stats) as f:
    final = json.loads(f.read().splitlines()[-1])
assert final["final"] and final["invalid_cells"] == 0 and final["non_finite"] == 0 and final["repeat_fallbacks"] == 0, final
assert final["clipped"] / final["samples"] < 0.001, final
for name in names:
    subprocess.run([player_bin, "check", os.path.join(work, "after-%s.ptp" % name)], check=True, timeout=300)
print("PASSED: %.0f s of audio, quietest half second %.4f rms" % (windows / 2, quietest))
