# Engine and generator: sound design, arrangement, mix

One defect affects all 7 styles: the pad plays one note, not a chord (section 1).
The largest mix limit: the engine has no sidechain and no ducking (section 2).

## 0. Basis

| Item | Value |
|---|---|
| Method | I read the source. I did not build it, run it, or listen to it. |
| Engine commit | `e4ba3bb21d3c65828fdb7b0987b6cd550b8adc20` (`engine.pin`) |
| Paths | `E/` = `engine/native/`. `src/` = this repository. `S/` = `engine/native/songcore/`. |
| Sample rate of the radio | 48000 Hz (`src/core/radio.h:16`) |

Labels: **read** = the source says it. **computed** = my arithmetic from the source.
**inferred** = my conclusion from the source; no test exists.
A line with no label is **read**.

## 1. Defect: the pad chord does not sound (inferred)

| Fact | Source |
|---|---|
| The generator writes a chord effect (`CHD`) on each pad note. | `src/gen/composer.cpp:312` |
| The engine sets the chord size to 0 for the synth types ACID, MONO, POLY, HOOVER. | `E/engine-mix.cpp:341-343`, `S/program.h:37-39` |
| The pad is type `POLY` in all 7 profiles. | `profiles/*.prof`, `[inst pad]` |

Conclusion: each pad plays only the root note, in all 7 profiles.

- `CHD` works for MACRO, FM, sampler and SoundFont (`E/engine-mix.cpp:343`).
- The `logic` stab is FM, so its chord sounds (inferred).
- Test: render one bar with only the pad track. Count the fundamentals in the spectrum. 1 = defect.
- Possible fixes (not tried): a MACRO or FM pad; or chord support for the VA synths in the engine.

## 2. The 5 most important limits for mixing

| # | Limit | Effect on a mix | Source |
|---|---|---|---|
| 1 | No sidechain input. No ducking effect. | The kick cannot push down the bass, pad or reverb. Only note gates and volume automation can imitate it. | `E/effects/fx-bus.h:63-68`, `E/effects/modules/bus-comp.h:43-55` |
| 2 | Synth voices are mono. A track has only volume and mute. | Width comes only from instrument pan, chorus, reverb and ping-pong delay. No width, mid/side or mono-bass control. | `E/engine-mix.cpp:1383`, `S/model.h:429-436` |
| 3 | No group bus. A bus runs beside the dry signal. | No group EQ or group compression on drums or synths. | `E/engine-mix.cpp:1488-1500`, `E/engine-buses.cpp:116-189` |
| 4 | 8 tracks, one voice on each. | Parts share tracks and cut each other. No layers without a free track. | `E/audio-defs.h:46`, `E/engine-mix.cpp:293` |
| 5 | The master stage has few controls. | Limiter: pre-gain only. OTT: fixed crossovers. No loudness target. | `E/effects/modules/limiter-module.h:6-21`, `E/effects/modules/ott-module.h:7` |

Two behaviours that each style guide must allow for:

- **Sends are pre-fader.** The instrument volume and the track volume do not change the
  reverb, delay or chorus feed (`E/engine-mix.cpp:1445-1501`). A quiet part is relatively wetter.
- **EQ has 3 bands.** A low cut or high cut is 2-pole (`E/effects/modules/eq-band-math.h:69`),
  about 12 dB per octave (inferred).

Pad send level against pad dry level, before the reverb gain (computed from the profiles,
n = 7, median +2.9 dB, range 0.0 to +6.0 dB):

| Profile | Pad volume / reverb send (hex) | Send minus volume |
|---|---|---|
| berlin-school | 58 / A0 | +5.2 dB |
| eye-q | 5C / 80 | +2.9 dB |
| harthouse | 30 / 60 | +6.0 dB |
| logic | 50 / 60 | +1.6 dB |
| radio | 60 / 60 | 0.0 dB |
| shingo-nakamura | 54 / 80 | +3.7 dB |
| tdj | 5C / 70 | +1.7 dB |

## 3. Engine tools that the generator does not use

| Tool | Engine | Generator now |
|---|---|---|
| Pan | per instrument, constant power | profile key exists; 0 of 7 profiles set it; all parts are at centre |
| Instrument EQ (3 bands) | yes | not set |
| Instrument filter (separate from the synth filter) | yes | not set |
| Drive, crush | yes | not set |
| Reverb input EQ, delay input EQ | yes | not set; no useful low cut on the reverb input (the Dragonfly high-pass is at 4 Hz, `E/effects/primitives/dragonfly/dragonfly-reverb.cpp:184`) |
| Reverb pre-delay, width, mod | yes | stays at the default preset: 20 (about 19 ms, computed), FF, 20 |
| Master EQ, OTT, DUST, limiter pre-gain | yes | default: off, 0, 0, ×1 |
| Bus compressor, filter, flanger, preamp, MVERB | yes | not used; one optional bus holds a chorus |
| Swing (grooves) | yes | not used (inferred from a text search) |

Sources: `src/core/radio.cpp:84-113` (instruments), `:166-182` (project), `:285-314` (patch),
`E/effects/modules/reverb-presets.h:41,101-102`, `S/project_ops.h:142-147`, `S/model.h:690-703`.

Inferred, not heard and not measured: centred parts, no EQ, an unfiltered reverb feed and
high pad sends are probable causes of "things not got their own space".

## 4. Signal path

```
per voice:  synth or sample -> crush -> drive -> filter -> EQ -> velocity and volume mods
                                                                   |
                           +---------------------------------------+
                           |                                       |
                 sends (pan applied) -> buses            instrument volume x track volume
                           |                                       -> pan
                           +------------------> sum <--------------+
                                                 |
                    master volume -> master EQ -> OTT or DUST -> limiter
```

Sources: `E/effects/instrument-chain.h:7-11`, `E/engine-mix.cpp:1445-1501`,
`E/engine-mix.cpp:1861-1889`, `E/effects/master-chain.h:54-70`.

## 5. Sound design

### 5.1 Instrument types (`S/model.h:69`, `:477-528`)

| Type | Base | Main parameters | Chord | Source |
|---|---|---|---|---|
| ACID | Open303 (TB-303) | wave, cutoff, resonance, env mod, decay, accent, slide, tune, distortion | no | `E/synths/va/acid/engine.cpp:135-136` |
| POLY | KR-106 (Juno-106) | switches, PWM, sub, noise, cutoff, resonance, env, LFO, key follow, ADSR | no | `E/synths/va/poly/engine.cpp:54-59` |
| MONO | SH-101 | see source | no | `E/synths/va/mono/engine.cpp:21-25` |
| HOOVER | DCO-2 | see source | no | `E/synths/va/hoover/engine.cpp:25-30` |
| MACRO | Braids, 47 models (includes SWRM, NOIS, VOWL, KICK, SNAR, CYMB) | model, timbre, colour | yes | `S/model.h:87-91` |
| FM | up to 6 operators | patch | yes | `S/fm_patch.h:12,88-107` |
| SAMPLER, SOUNDFONT | audio files, SF2 | start, end, loop, slices | yes | `S/model.h:69` |

The radio uses ACID, POLY, MONO, HOOVER, MACRO and FM. It loads no samples (inferred from `make_instrument`).

### 5.2 Filter, EQ, drive

| Tool | Range | Source |
|---|---|---|
| Filter types | off, LP, HP, BP, notch, peak (not offered in the app), K35, ladder | `S/voice_codes.h:74-76` |
| Filter cutoff | 20 Hz to 20 kHz; drive only on the state-variable types | `E/effects/modules/filter-module.h:10-12` |
| EQ band types | off, low shelf, low cut, bell, high shelf, high cut | `E/effects/modules/eq-band-math.h:8` |
| EQ gain and frequency | ±12 dB (not on cuts), 20 Hz to 20 kHz | `E/effects/modules/eq-module.h:6,125-139` |
| Bell Q | 0.1 to 10 | `E/effects/modules/eq-band-math.h:15-24` |
| EQ targets | instrument, reverb input, delay input, bus input, master; 128 presets | `S/model.h:500,667,692,695,697,703` |
| Drive | level-compensated | `E/effects/modules/drive-module.h:7-20` |

### 5.3 Envelopes and modulation

| Tool | Value | Source |
|---|---|---|
| Mod slots | 4 per instrument | `S/model.h:343-357,493` |
| Sources | AHD, ADSR, LFO, tracking, scalar, envelope, velocity | `S/voice_codes.h:12` |
| Destinations | include volume, pan, pitch, filter cutoff, resonance, timbre, colour | `S/voice_codes.h:15-21` |
| LFO rate | 0.078 to 20 Hz, not tempo-synced (inferred from the formula) | `S/program.h:249-250` |
| Tables | 16 rows of transpose, volume, effects | `S/model.h:287-291,326-332` |

### 5.4 Effects per step (3 slots per step, `S/model.h:246`)

`S/effect_codes.h:15-149`: volume, pan, reverb send, delay send, bus sends, track volume,
master volume, ramp automation (AUS/AUF), cutoff, resonance, LPF, HPF, BPF, drive, crush,
delay time, chord, groove.

The generator has 2 slots per cell and 5 effects: chord, LPF, HPF, reverb send, delay send
(`src/gen/unit.h:17,34`, `src/core/radio.cpp:26-35`). It cannot write volume, track volume or pan.

## 6. Buses and effects

8 buses: 0 reverb, 1 delay, 2 to 7 optional (`S/send_cells.h:13-29`). Parameters: `S/bus_fx.h:60-87`.
A bus can send to another bus; the engine blocks loops (`S/bus_graph.h:14-63`).

| Effect | Facts | Source |
|---|---|---|
| Reverb | DEFAULT, HALL, ROOM, PLATE, FOIL. PLATE and FOIL ignore size and mod. Pre-delay 0 to 150 ms. Damp, width, input EQ. | `E/effects/modules/reverb-presets.h:30-35,93-102`, `reverb-module.h:14-19` |
| Delay | 1/1 to 1/32, triplets, dotted. Maximum 2 s. Tone, wobble, input EQ. Ping-pong sums to mono and drops the source pan. | `E/effects/modules/delay-module.h:11-24,145-151,232-235` |
| Chorus | Juno modes I, II, I+II. Mono input. | `E/effects/modules/bus-chorus.h:3-5,43` |
| Compressor | RMS 5 ms, knee 6 dB, threshold -48 to 0 dB, ratio 1:1 to infinity, attack 0.1 to 200 ms, release 20 ms to 2 s, makeup 0 to +24 dB. Detector = its own input. | `E/effects/modules/bus-comp.h:8-10,31-55` |
| Filter, flanger, preamp, MVERB | present; I did not read their internals | `S/send_cells.h:20-29` |

Each bus has a CPU cost estimate (`S/bus_fx.h:121`).

**Ducking.** A text search found no sidechain and no ducking path. An unused DaisySP compressor has a
sidechain method (`E/effects/primitives/daisysp/compressor.h:49-51`); I found no file that uses it.
Possible imitations (inferred, not tested): volume or track-volume effects per step, ramp
automation, tables, an LFO on volume (not tempo-synced).

**Group bus workaround (inferred, not tested).** Set the instrument volume to 0 and send it to
an optional bus. The send is pre-fader, so only the bus path sounds. The bus then acts as a group.

## 7. Master chain

Order: master volume, master EQ, OTT or DUST, limiter (`E/engine-mix.cpp:1861-1889`).

| Stage | Facts | Source |
|---|---|---|
| OTT | 3 bands, crossovers 88.3 Hz and 2.5 kHz, upward and downward compression, stereo-linked. One depth control. | `E/effects/modules/ott-module.h:7,76,108-113` |
| DUST | low shelf, low-pass, tube, FET compressor, wow, bit crush, soft clip. One depth control. | `E/effects/modules/dust-chain.h:1-12` |
| Limiter | one per channel, not stereo-linked | `E/effects/modules/limiter-module.h:6-21` |
| Limiter time | attack coefficient 0.05 (about 0.4 ms), release 0.00002 per sample (about 1.0 s), computed at 48 kHz | `E/effects/primitives/daisysp/limiter.cpp:23` |
| Limiter level | output = soft clip of 0.7 × signal. Small signals: -3.1 dB. Steady peaks at or above full scale: -4.3 dBFS (computed). No fixed ceiling on fast transients. | `E/effects/primitives/daisysp/limiter.cpp:24-25`, `dsp.h:264-267` |
| Limiter control | pre-gain ×1 to ×4 | `E/engine-params.cpp:304` |

The radio runs master volume C0 (-2.5 dB, computed) and pre-gain ×1.
A search for a loudness meter in the engine was not complete.

## 8. Arrangement (generator)

| Can | Source |
|---|---|
| Sections and 8-bar units, with a tempo per unit | `src/gen/unit.h:9-16`, `src/gen/composer.cpp:116-139,487` |
| Play rules per part: from unit, last unit, half, cut, energy | `src/gen/profile.h:20-37`, `src/gen/composer.cpp:223-231` |
| Snare roll, noise riser, crash, fills | `src/gen/composer.cpp:282-294,406-409,427-459` |
| Low-pass sweep on the two sequence parts | `src/gen/composer.cpp:359-360` |
| Pad gate by pattern (the present substitute for pumping) | `src/gen/composer.cpp:296-306`, `docs/PROFILES.md:114` |
| Agent sections with notes per track (MCP `queue_section`) | `src/core/commands.cpp` |

| Limit | Source |
|---|---|
| Track map is fixed. Stab, second sequence, riser and crash share one track. The snare roll uses the clap track. | `src/gen/composer.cpp:89,283-287` |
| 10 instruments | `src/gen/unit.h:16` |
| Section levels exist only for pad volume, lead volume, reverb wet, delay wet. | `src/gen/profile.h:35-36` |
| Drum notes are fixed (kick 36, clap 50, hat 72). The kick is not tuned to the key. | `src/gen/composer.cpp:88` |
| The bass root stays in one octave from `low`. | `src/gen/composer.cpp:265` |

## 9. What a style guide can ask for

| Request | Needs |
|---|---|
| Pan a part; set reverb, delay or chorus send; set volume | profile edit only |
| Synth cutoff, resonance, envelope, FM operators, MACRO model | profile edit only |
| Reverb type, size, decay, damp; delay time, feedback, tone, ping-pong; chorus | profile edit only |
| Instrument EQ, filter, drive, crush, mod slots, tables | code: `radio.cpp` and the profile format |
| Reverb pre-delay, reverb and delay input EQ, master EQ, OTT, DUST, limiter pre-gain | code: `radio.cpp` and the profile format |
| Bus compressor | code: put it on a second optional bus; it works on that bus only |
| Volume or pan automation, swing | code: composer and `unit.h` |
| Chord on a VA synth; sidechain; group bus; per-part stereo width; stereo-linked limiter | engine change |

Profile keys: `src/gen/profile.cpp:229-275`, `docs/PROFILES.md`.

## 10. Not checked

- Nothing is built or run. No audio is rendered, measured or heard.
- The pad defect in section 1 has no render test.
- The bus-only workaround in section 6 has no test.
- I did not read the internals of MVERB, flanger, preamp, bus filter or DUST.
- I did not read the sampler and SoundFont paths in full.
