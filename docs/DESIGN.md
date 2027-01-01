# Design

## Parts

| Part | Files | Job |
|---|---|---|
| Profiles | `profiles/`, `src/gen/profile.*` | a style as data; the build puts the text into the program |
| Composer | `src/gen/` | seed, profile and settings in, 8-bar units out; integer arithmetic; no engine |
| Core | `src/core/` | writes units into a tracker song, runs the sequencer and engine, takes commands |
| Player | `src/player/` | PCM on stdout, control socket, statistics |
| Web | `src/web/`, `web/` | the core as WebAssembly in a Web Worker |
| Tracker page | `src/web/screen.*`, `web/tracker.*` | the engine's UI draws the song that plays; the worker sends 2 pictures a buffer |
| Head unit | `src/face/`, `web/index.html`, `web/page.js` | the tracker's canvas draws the display and `paint.h` the faceplate, from state and audio; a second small WebAssembly program, on the page itself, so a button shows at once |
| MCP | `mcp/trance_mcp.py` | stdio JSON-RPC to the player's socket |

## Choices

| Choice | Reason |
|---|---|
| Use the tracker's sequencer and `.ptp` model, not direct engine calls | saved bars are exactly what TranceTracker plays |
| Pinned checkout (`engine.pin`), not a submodule | no engine source in this repo; one line changes the version |
| One thread: control work between audio blocks | a render faster than real time cannot overrun the sequencer's 250 ms look-ahead |
| Unix socket | local only; file mode 0600; no network port |
| The player validates commands, not the MCP server | the socket is the trust boundary |
| Web audio: an `<audio>` element fed by MediaSource with uncompressed FLAC (`web/flac.js`, `web/player.js`): 3 s ahead, 30 s while hidden. `?route=live` schedules buffers on an `AudioContext`. No `AudioWorklet` | works over plain HTTP; the browser's media threads play what it has buffered, and it is a media element to Android. MediaSource takes no PCM or WAV |
| Drum samples, CC0, embedded in the program | synthesised drums sound like chiptune (the owner's order); `sounds/` holds the files, their licence and their SHA-256 |
| The samples are written to a temporary folder at start | the engine loads files; the folder is removed at exit (not after a kill) |

## Endless play inside fixed limits

The song format has 256 phrases and 256 chains. The player uses 128 phrases and 16 chains.

- The song has two rows. Each row is 8 bars on 8 tracks.
- The sequencer loops the two rows.
- When row A starts to play, the composer rewrites row B in place.
- The sequencer reads at most 250 ms ahead, so it does not read a row during the rewrite.

Instruments: 3 banks of 11. A change of profile loads the next bank. The sounding notes keep theirs.

Bounded state: 2 units, 32 units of history for `save_bars`, 8 queued sections, 2048 unit hashes,
64 lead motifs. Frame counters are 64-bit. The player calls `playheads()` on every control step;
that call also prunes the sequencer's position log.

## Form

The profile gives the form, the section lengths, the tempo range and the harmony (`docs/PROFILES.md`).
One unit is 8 bars. A cycle gets a new key, mode, chord progression, patterns, sequence lines, lead
motif and timbre. A change of profile starts a new cycle.

## No repeat: what is true and what tests it

| Guarantee | Mechanism | Test (`tests/test_composer.cpp`) |
|---|---|---|
| No generated unit has the same notes and hits as any of the 2047 before it (≥ 7.5 h at 145 BPM), across profile switches too. A transposed copy counts as the same | a hash of each unit, pitches relative to the key; on a match the unit is drawn again | the default: 2 seeds × 24 h of units; each profile: 3000 units. Compared as text, independent of the hash |
| Each cycle's lead motif differs in ≥ 6 of 32 steps from the 64 before it | redraw | same run |

Limits of the claim:

- It is about note data. Two units that differ by a few ghost hits or acid notes count as different.
  Whether a listener hears a repeat is a judgement. No test measures it.
- Loops inside a unit (kick, bass, a 16-step acid line) repeat by design. That is the style.
- Sections an agent writes repeat as asked.
- Redraw stops after 64 tries (or 32 for the motif) and accepts. `repeat_fallbacks` counts unit cases;
  the tests require 0.

## Determinism

The same seed and the same commands at the same units give the same note data. The audio samples are
not bit-equal between runs: the engine seeds some modulation from the clock.

## Original material

The composer draws chords, sequences and leads at random inside the profile's limits. Rhythm
patterns and chord progressions in the profiles are common building blocks, written for this project. It contains no melody
from any song. A chance likeness to an existing tune is possible and is not checked. Instrument
settings are in the profiles.

## Audio code rule

The player counts `operator new` and `delete` inside `processLiveBlock`. CI requires no new ones
after the first 10 minutes. Not counted: direct `malloc` calls in C code. The engine takes mutexes to
drain its queues; with one thread they are never contended. In the browser, the audio callback only
copies samples that the worker made.

## What CI measures

Per profile: a 150 s sample, and 20 minutes of audio with the checks below (memory and allocations
after minute 5, RMS > 0.01). A switch through all profiles with no half second under -60 dBFS.

The default: 2 hours of audio in one process: faster than real time, memory growth after minute 10 ≤ 8 MB, RMS
> 0.02, no silence over 3 s, clipped samples < 0.1 %, no NaN, no invalid cell. Then MCP commands
against a running player, a load and play of the saved `.ptp`, and the web page in headless Chromium.

Not measured: runs of days or weeks, sound quality, likeness to a profile's reference, CPU load on a small computer, browsers other than
Chromium, the web page over long times.
