#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Drives the MCP server against a running player.  usage: mcp_test.py PLAYER MCP_SERVER WORKDIR"""
import json
import os
import socket
import subprocess
import sys
import time

player_bin, server_py, work = sys.argv[1:4]
os.makedirs(work, exist_ok=True)
sock = os.path.join(work, "t.sock")
stats = os.path.join(work, "stats.jsonl")

player = subprocess.Popen([player_bin, "--seed", "11", "--realtime", "--socket", sock, "--save-dir", work,
                           "--stats", stats], stdout=subprocess.DEVNULL)
server = subprocess.Popen([sys.executable, "-I", server_py, "--socket", sock],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
ident = 0


def rpc(method, params=None):
    global ident
    ident += 1
    server.stdin.write(json.dumps({"jsonrpc": "2.0", "id": ident, "method": method, "params": params or {}}) + "\n")
    server.stdin.flush()
    reply = json.loads(server.stdout.readline())
    assert reply["id"] == ident, reply
    return reply


def tool(tool_name, **args):
    result = rpc("tools/call", {"name": tool_name, "arguments": args})["result"]
    body = json.loads(result["content"][0]["text"])
    assert result["isError"] == (not body["ok"]), result
    return body


def ok(tool_name, **args):
    body = tool(tool_name, **args)
    assert body["ok"], (tool_name, args, body)
    return body


def refused(tool_name, **args):
    body = tool(tool_name, **args)
    assert not body["ok"] and body["error"], (tool_name, args, body)
    return body["error"]


def wait_for(what, cond, seconds=60):
    end = time.time() + seconds
    while time.time() < end:
        state = ok("get_state")
        if cond(state):
            print("ok:", what, flush=True)
            return state
        assert player.poll() is None, "the player died"
        time.sleep(0.25)
    raise AssertionError("timed out: " + what)


def raw(data):
    """Bytes straight to the player's socket, to check that it survives malformed requests."""
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        s.settimeout(10)
        try:
            s.connect(sock)
            s.sendall(data)
            return s.recv(65536)
        except OSError:
            return b""


try:
    for _ in range(100):
        if os.path.exists(sock):
            break
        time.sleep(0.1)
    assert rpc("initialize", {"protocolVersion": "2025-06-18"})["result"]["capabilities"] == {"tools": {}}
    server.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
    names = [t["name"] for t in rpc("tools/list")["result"]["tools"]]
    assert names == ["get_state", "get_profiles", "set_profile", "set", "skip_section", "queue_section", "clear_queue",
                     "save_bars"], names
    assert rpc("nope")["error"]["code"] == -32601

    listed = ok("get_profiles")
    assert listed["playing"] == "radio" and [p["name"] for p in listed["profiles"]][0] == "radio", listed
    assert len(listed["profiles"]) == 18, listed
    refused("set_profile", name="no-such-style")
    refused("set_profile")

    state = ok("get_state")
    assert state["section"] == "intro" and state["seed"] == "11" and 130 <= state["bpm"] <= 145, state

    ok("set", bpm=144, key="E phrygian", energy=90, density=80)
    for bad in ({"bpm": 200}, {"bpm": "fast"}, {"key": "H"}, {"energy": -1}, {"density": 1.5}, {"volume": 3}):
        refused("set", **bad)

    bar = "A1 . A1 A1 . . A1 . - . . . A1:100 . . ."
    wrong = [
        {"tracks": {"bass": ["A1 . ."]}}, {"tracks": {"bass": ["Z9 " + ". " * 15]}}, {"tracks": {"tuba": [bar]}},
        {"tracks": {"bass": [bar] * 9}}, {"repeat": 99}, {"style": "waltz"}, {"name": "x" * 99}, {"extra": 1},
        {"tracks": {"kick": ["x:999 " + ". " * 15]}}, {"chords": ["Am"]}, {"tracks": {"bass": [5]}},
    ]
    for section in wrong:
        refused("queue_section", section=section)
    for junk in (b"", b"{", b"[1,2]", b"null", b'{"cmd":5}', b'{"cmd":"no"}', b'{"cmd":"set","bpm":1e999}',
                 b"\xff\xfe{", b"[" * 60000, b"x" * 100000):
        raw(junk + b"\n")
    ok("get_state")
    print("ok: bad input refused, player alive", flush=True)

    ok("skip_section")
    wait_for("the new settings and the skipped section",
             lambda s: s["bpm"] == 144 and s["key"] == "E phrygian" and s["section"] == "build")

    ok("queue_section", section={"name": "mine", "style": "drop", "repeat": 2, "chords": ["Em", "C", "G", "D"],
                                 "tracks": {"bass": [bar.replace("A1", "E1")], "lead": [], "kick": ["x . . . " * 4]}})
    state = wait_for("the queued section plays", lambda s: s["section"] == "agent:mine", 90)
    assert state["chords"] == ["Em", "C", "G", "D"], state
    wait_for("it ends and the form goes on", lambda s: not s["section"].startswith("agent:"), 90)

    refused("save_bars", bars=8, name="../escape")
    refused("save_bars", bars=0)
    saved = ok("save_bars", bars=32, name="clip")
    assert saved["bars"] == 32 and os.path.getsize(saved["path"]) > 1000, saved
    subprocess.run([player_bin, "check", saved["path"]], check=True, timeout=300)
    print("ok: the saved .ptp loads and plays", flush=True)

    ok("set", bpm="auto", key="auto")
    ok("clear_queue")
    assert player.poll() is None
finally:
    server.stdin.close()
    player.terminate()
    player.wait(timeout=30)
    server.wait(timeout=30)

with open(stats) as f:
    final = json.loads(f.read().splitlines()[-1])
assert final["final"] and final["invalid_cells"] == 0 and final["non_finite"] == 0, final
print("PASSED", final)
