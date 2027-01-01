<p align="center"><img src="art/monkey.svg" width="240" alt="A wind-up monkey with cymbals"></p>

# trance-radio

Endless generated trance, played by the [TranceTracker](https://github.com/one-2/TranceTracker) engine.
The generator is code, not a language model. It uses no tokens while it runs.

## Phone app (Android)

"Headgun": the same car radio head unit as the web page, with the monkey on top. The monkey clashes
its cymbals on the hats, cymbals and noise. It starts muted with the app and plays on with the screen off. Mute is also in the notification.
A call silences it until the call ends. Another player mutes it. Swipe the app from the recent apps to switch it off. A new station starts at once. arm64 only, Android 8 or later.

Web page and app: each station plays like a real one. At the load it is 10 to 70 minutes into its programme,
at a random point, and it plays on while another station is heard or the radio is muted. A join starts on
a 16th step without audio from before it, so the reverb, the delay and a held chord are missing at first.

The web page plays through an `<audio>` element that MediaSource feeds, so the browser can go on when it is
minimised. It keeps 30 s ahead while hidden. If the sound did not go on all the time, the line under the unit
says what happened when you come back. `?route=live` is the former way (Web Audio), to compare on a device.

If the sound clicks, look for a count: "Late buffers" under the web unit, "Audio underruns" at the bottom of
the app. It shows only above 0. Without a count the click has another cause. On the web, `?route=direct`
is the former way without the `<audio>` element.

To install, add `https://github.com/one-2/trance-radio` to
[Obtainium](https://github.com/ImranR98/Obtainium) and turn on "Include prereleases".

CI builds it (`.github/workflows/app.yml`). A push to `mobile-test` publishes a signed pre-release.

## Build

Linux, CMake 3.22 or later, a C++17 compiler.

```sh
sh tools/fetch-engine.sh        # engine/ at the commit in engine.pin
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target trance-radio -j
```

## Profiles

A profile selects the whole style: `radio` (default), `eye-q`, `harthouse`, `logic`,
`shingo-nakamura`, `tangerine-dream`, `tdj`, `kraftwerk`, `orbital`, `superstition`, `oliver-lieb`,
`resistance-d`, `klaus-schulze`, `torsten-fenslau`, `jam-and-spoon`, `james-holden`, `john-tejada`,
`capricorn`. Each is a text file in `profiles/`. See `docs/PROFILES.md`.

**The radio has no connection with any artist or record label named in a profile.** A name says which
style the profile refers to. All notes are generated. No melody, riff or song is copied. The drums
are CC0 samples (`sounds/README.md`); `tdj` and `kraftwerk` synthesise their drums, `john-tejada` its kick and snare.

## Listen

The player writes 48000 Hz stereo signed 16-bit PCM to stdout. The pipe sets the speed.

```sh
./build/trance-radio --seed 1 | aplay -f S16_LE -r 48000 -c 2
```

Or with FFmpeg: `./build/trance-radio | ffplay -nodisp -f s16le -ar 48000 -ch_layout stereo -i -`

| Option | Effect |
|---|---|
| `--profile NAME` | the style (default `radio`); `trance-radio profiles` lists them |
| `--seed N` | the same seed, profile and commands give the same notes (default 1) |
| `--seconds S` | stop after S seconds (default: never) |
| `--realtime` | pace by the clock, for an output that does not block |
| `--socket PATH` | control socket (default `$XDG_RUNTIME_DIR/trance-radio.sock`, else `/tmp/trance-radio-UID.sock`) |
| `--no-socket` | no control |
| `--save-dir DIR` | where saved `.ptp` files go (default `.`) |
| `--stats FILE` | one JSON line per minute of audio |

## Steer it with an agent (MCP)

Start the player, then add the server to the MCP client:

```sh
claude mcp add trance-radio -- python3 /path/to/trance-radio/mcp/trance_mcp.py
```

Or in a client configuration file:

```json
{"mcpServers": {"trance-radio": {"command": "python3", "args": ["/path/to/trance-radio/mcp/trance_mcp.py"]}}}
```

Add `"--socket", "PATH"` to `args` if the player uses `--socket`.

| Tool | Effect |
|---|---|
| `get_state` | profile, section, bar, BPM, key, chords, settings, queue |
| `get_profiles` | the profiles with their tempo ranges, and the one that plays |
| `set_profile` | change the style from the next 8-bar unit, without a gap |
| `set` | `bpm` (inside the profile's `bpm_set`, or `auto`), `key` (`A`, `F# phrygian`, `auto`), `energy`, `density` (0-100) |
| `skip_section` | end the current section after the current 8-bar unit |
| `queue_section` | play a section the agent wrote; a wrong one is refused with the reason |
| `clear_queue` | drop queued sections |
| `save_bars` | save the last N bars (whole 8-bar units, up to 256) as a `.ptp` |

A change is heard at the next 8-bar unit (8 bars take 13-24 s, by tempo). In the last bar of a unit it is heard one unit later.

A saved `.ptp` has one tempo and one set of instrument settings: those of the newest unit. It holds
only the newest units of one profile.

## Web page

"Headgun": a car radio head unit in the style of the 2000s, with the monkey on top. The dot-matrix display
shows the station, BPM, key, section, bar, seed and a picture of the audio. A long station name scrolls.
The radio is always on: there is no play and no stop. It starts muted, without a press. Where a browser
refuses even muted audio, the first press starts it. The keys and the knob on the faceplate are the only input:

| Button | Key | Effect |
|---|---|---|
| MUTE | space | mute or unmute |
| `<<`, `>>` | left, right arrow | previous, next station, at once; walks all 17 |
| BAND | b | the next of three banks on the preset keys; the station goes on |
| 1 to 6 | 1 to 6 | choose a station of the bank shown, at once |
| DISP (the knob) | | spectrum, scope or tunnel |

The unit shows a station's number as dotted binary, like a tuner's frequency: station 1 is 00.01, 6 is 01.10,
16 is 100.00. The keys 1 to 6 of a keyboard pick the six preset keys from left to right.

Under the unit is a link to the original recordings of the artist or label whose name the station has.
It is not the station's music. The sources for the links are in docs/PROFILES.md.

`?seed=N` picks the seed and `?profile=NAME` the station. Static files only. `src/face/` draws the unit,
for this page (`face.wasm`) and for the Android app.
CI builds it and uploads it as the artifact `web`. To serve it:

```sh
python3 -m http.server -d path/to/web 8000
```

### Tracker screen, for an iframe

`tracker.html`, in the same folder, shows the TranceTracker PHRASE screen of the music that plays.
The engine's own UI draws it. It is read-only: no click or key on the screen does anything. It follows
one track and moves to the next track with notes every 2 bars. `?seed=N` and `?profile=NAME` work as on
the first page. The screen is 4:3 and fills the frame, less a 32 px line below it.

```html
<iframe src="radio/tracker.html" allow="autoplay" width="640" height="512" title="Headgun tracker"></iframe>
```

It starts muted, and **Sound on** is shown under the screen until the sound is on.

## Licence

GPL-3.0-or-later. The engine's SH-101 part is **AGPL-3.0**. See `NOTICE.md`.

Design and limits: `docs/DESIGN.md`.
