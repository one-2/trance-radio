#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""MCP server (stdio, JSON-RPC 2.0, one message per line) for a running trance-radio player.

Standard library only. It talks to the player's local Unix socket and nothing else.
The player checks every value; this file only forwards.
"""
import json
import os
import socket
import sys

PROTOCOL = "2025-06-18"


def default_socket():
    runtime = os.environ.get("XDG_RUNTIME_DIR")
    if runtime:
        return os.path.join(runtime, "trance-radio.sock")
    return "/tmp/trance-radio-%d.sock" % os.getuid()


def schema(properties=None, required=None):
    s = {"type": "object", "properties": properties or {}, "additionalProperties": False}
    if required:
        s["required"] = required
    return s


SECTION_HELP = """A section of 8 bars, played `repeat` times. Tracks you omit are generated.
tracks: kick, clap, hats, bass, acid, pad, lead, fx. Each is a list of 1-8 bar strings (cycled to 8);
[] silences the track. A bar is 16 tokens separated by spaces, one per 16th note.
Tokens: "." nothing, "-" note off, ":V" sets velocity 1-127 (for example "A2:90").
kick, clap, hats: x (hit), X (accent); hats also o (open).
bass, acid, pad, lead: note names, C4 = middle C (bass MIDI 24-60, acid 36-84, pad 40-76, lead 48-96).
pad also takes chords: A3=min, F3=maj7 (maj min sus2 sus4 dim maj7 min7 7 add9 madd9).
fx: x (noise hit) or a note (stab, MIDI 36-72).
chords: optional, 4 names (one per 2 bars) such as ["Am","F","C","G"] for the generated tracks."""

TOOLS = [
    {"name": "get_state", "description": "Section, bar, BPM, key, chords, settings and queue of the running player.",
     "inputSchema": schema()},
    {"name": "get_profiles", "description": "The styles (profiles) the player has, with their tempo ranges, and the one that plays.",
     "inputSchema": schema()},
    {"name": "set_profile", "description": "Change the whole style from the next 8-bar unit, without a gap. get_profiles lists the names.",
     "inputSchema": schema({"name": {"type": "string", "maxLength": 31}}, ["name"])},
    {"name": "set", "description": "Change settings from the next 8-bar unit. \"auto\" gives bpm or key back to the generator.",
     "inputSchema": schema({
         "bpm": {"description": "a number inside the profile's bpm_set range, or \"auto\""},
         "key": {"type": "string", "description": "\"A\", \"F# phrygian\" (minor, harmonic-minor, phrygian, dorian, major) or \"auto\""},
         "energy": {"type": "integer", "minimum": 0, "maximum": 100},
         "density": {"type": "integer", "minimum": 0, "maximum": 100}})},
    {"name": "skip_section", "description": "End the current section after the current 8-bar unit.",
     "inputSchema": schema()},
    {"name": "queue_section", "description": "Queue a section you wrote. It is checked and refused if wrong.\n" + SECTION_HELP,
     "inputSchema": schema({"section": {
         "type": "object", "additionalProperties": False,
         "properties": {
             "name": {"type": "string", "maxLength": 31},
             "style": {"type": "string", "enum": ["intro", "build", "drop", "breakdown"]},
             "repeat": {"type": "integer", "minimum": 1, "maximum": 8},
             "chords": {"type": "array", "items": {"type": "string"}, "minItems": 4, "maxItems": 4},
             "tracks": {"type": "object", "additionalProperties": {"type": "array", "items": {"type": "string"}, "maxItems": 8}},
         }}}, ["section"])},
    {"name": "clear_queue", "description": "Drop every queued section.", "inputSchema": schema()},
    {"name": "save_bars", "description": "Save the last N bars as a .ptp that TranceTracker opens. Whole 8-bar units; up to 256 bars.",
     "inputSchema": schema({"bars": {"type": "integer", "minimum": 1, "maximum": 256},
                            "name": {"type": "string", "maxLength": 64}}, ["bars"])},
]


def ask_player(path, request):
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        s.settimeout(10)
        s.connect(path)
        s.sendall(json.dumps(request).encode() + b"\n")
        reply = b""
        while not reply.endswith(b"\n"):
            chunk = s.recv(65536)
            if not chunk:
                break
            reply += chunk
            if len(reply) > 1 << 20:
                raise OSError("reply too long")
    return json.loads(reply)


def call_tool(path, params):
    name = params.get("name")
    args = params.get("arguments") or {}
    if name not in [t["name"] for t in TOOLS] or not isinstance(args, dict):
        return None
    request = dict(args)
    request["cmd"] = name
    try:
        reply = ask_player(path, request)
    except (OSError, ValueError) as e:
        reply = {"ok": False, "error": "no player at %s: %s" % (path, e)}
    return {"content": [{"type": "text", "text": json.dumps(reply)}], "isError": not reply.get("ok", False)}


def handle(path, message):
    if not isinstance(message, dict):
        return {"jsonrpc": "2.0", "id": None, "error": {"code": -32600, "message": "invalid request"}}
    method, ident = message.get("method"), message.get("id")
    params = message.get("params") or {}
    if ident is None:
        return None  # a notification
    result, error = None, None
    if not isinstance(params, dict):
        error = {"code": -32602, "message": "params must be an object"}
    elif method == "initialize":
        result = {"protocolVersion": params.get("protocolVersion", PROTOCOL), "capabilities": {"tools": {}},
                  "serverInfo": {"name": "trance-radio", "version": "1"}}
    elif method == "ping":
        result = {}
    elif method == "tools/list":
        result = {"tools": TOOLS}
    elif method == "tools/call":
        result = call_tool(path, params)
        if result is None:
            error = {"code": -32602, "message": "unknown tool or bad arguments"}
    else:
        error = {"code": -32601, "message": "method not found"}
    out = {"jsonrpc": "2.0", "id": ident}
    out["error" if error else "result"] = error if error else result
    return out


def main():
    path = default_socket()
    if len(sys.argv) == 3 and sys.argv[1] == "--socket":
        path = sys.argv[2]
    elif len(sys.argv) != 1:
        sys.exit("usage: trance_mcp.py [--socket PATH]")
    for line in sys.stdin:
        if not line.strip():
            continue
        try:
            message = json.loads(line)
        except (ValueError, RecursionError):
            reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}}
        else:
            reply = handle(path, message)
        if reply is not None:
            sys.stdout.write(json.dumps(reply) + "\n")
            sys.stdout.flush()


if __name__ == "__main__":
    main()
