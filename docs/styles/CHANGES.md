# Changes to the generator and the profiles

The first 6 changes need only profile edits. I tested changes 1–6 together on a scratch copy.
The repository code and profiles are unchanged.

The order is by effect on the mix and on the space of each part (**J**, from the measurements).
Labels are in [README.md](README.md). Common rules are in [mix-and-space.md](mix-and-space.md).

## Engine limits that shape this list

| Limit | Consequence | Source in code |
|---|---|---|
| No sidechain and no ducking | the kick cannot push other parts down | `engine/native/effects/modules/bus-comp.h:43-55` |
| A virtual-analog synth voice plays one note | a `POLY` pad has no chord | `engine/native/engine-mix.cpp:343` |
| Sends are taken before the instrument volume | lower `volume` and the sends together | `engine/native/engine-mix.cpp:1445-1501` |
| Synth voices are mono; no per-part width | width comes from pan, chorus, reverb, ping-pong delay | `engine/native/engine-mix.cpp:1383` |
| No group bus | no group EQ or compression | `engine/native/engine-buses.cpp:116-189` |
| 8 tracks, one voice each | no free track for chord notes or layers | `src/gen/unit.h` |
| Master: limiter pre-gain only | no ceiling, no loudness target | `engine/native/effects/modules/limiter-module.h:6-21` |
| Ping-pong delay sums to mono | a panned part has a centred echo | `engine/native/effects/modules/delay-module.h` |

## Summary

| # | Change | Engine work | Code work |
|---|---|---|---|
| 1 | Pad: play the chord and lower the level | no | no |
| 2 | Bass: remove the sub-oscillator weight and raise the level | no | no |
| 3 | Put the lead (or the main sequence) above the pad | no | no |
| 4 | Make the breakdown quieter than the drop | no | no |
| 5 | Reduce the reverb where it covers the dry sound | no | no |
| 6 | Pan the hats, sequence and stab | no | no |
| 7 | Low cut and dip on each instrument | no | yes |
| 8 | Filter the reverb and delay feed; add pre-delay | no | yes |
| 9 | Move bass notes off the kick | no | no |
| 10 | Pumping: sidechain (or volume automation) | yes (or code only) | yes |
| 11 | Loudness: limiter pre-gain | no | yes |
| 12 | Tune the kick to the key | no | yes |
| 13 | Better pad: chord on the virtual-analog synths | yes | no |

## Checks

A program renders each part alone and the full mix, then applies these checks.
The limits are my judgement. The sources give the direction, not all the numbers.

| ID | Check (RMS level in dB; "drop" = all units of the first drop) | Limit | Basis |
|---|---|---|---|
| C1 | bass minus kick, 60–120 Hz band, drop | -9 or more | S [s084] |
| C2 | pad minus kick, total, drop | -4 or less | S [s121] |
| C3 | lead minus pad, total, drop | 0 or more | S [s084] |
| C4 | breakdown minus drop, full mix | -2 or less (not berlin) | S [s127], S [s132] |
| C5 | main sequence minus pad, drop (berlin) | 0 or more | J |
| C6 | bass: 20–60 Hz band minus 60–120 Hz band | 0 or less | S [s102], S [s084] |
| C7 | pad alone, one chord: chord-tone fundamentals | 3 or more | — |
| C8 | full mix minus full mix with reverb and delay return off | drop +3 or less; breakdown +6 or less | J |
| C9 | hat or sequence alone: right minus left level | 2 to 6 dB, sign as planned | J |

### Results, median of 3 seeds

| Check | eye-q | harthouse | logic | shingo | berlin | tdj |
|---|---|---|---|---|---|---|
| C1 before | -15.9 ✗ | -33.2 ✗ | -4.4 ✓ | -29.1 ✗ | — | -12.2 ✗ |
| C1 after | -6.7 ✓ | -8.3 ✓ | -4.4 ✓ | -7.3 ✓ | — | -6.7 ✓ |
| C2 before | +5.3 ✗ | — | -6.2 ✓ | +3.9 ✗ | — | -1.6 ✗ |
| C2 after | -8.2 ✓ | — | -11.9 ✓ | -5.7 ✓ | — | -5.6 ✓ |
| C3 before | -10.8 ✗ | — | -8.1 ✗ | -1.2 ✗ | -6.2 ✗ | -2.6 ✗ |
| C3 after | +4.1 ✓ | — | +2.8 ✓ | +5.7 ✓ | +0.8 ✓ | +1.4 ✓ |
| C4 before | +2.5 ✗ | -11.1 ✓ | -6.0 ✓ | +4.6 ✗ | — | -2.6 ✓ |
| C4 after | -5.2 ✓ | -10.0 ✓ | -6.4 ✓ | -3.1 ✓ | — | -5.8 ✓ |
| C5 before → after | — | — | — | — | -11.5 → +1.9 ✓ | — |
| C6 before | +0.8 ✗ | +11.4 ✗ | -4.6 ✓ | +20.2 ✗ | +21.2 ✗ | -4.1 ✓ |
| C6 after | -5.0 ✓ | -4.5 ✓ | -4.6 ✓ | -9.2 ✓ | +21.2 ✗ | -5.4 ✓ |
| C8 before, drop / breakdown | +2.1 / +5.3 ✓ | +0.1 / +0.5 ✓ | +0.1 / +2.3 ✓ | +1.6 / +4.6 ✓ | +7.4 / +10.0 ✗ | +0.4 / +1.5 ✓ |
| C8 after | +0.5 / +2.0 ✓ | +0.1 / +0.6 ✓ | +0.1 / +1.4 ✓ | +0.8 / +2.2 ✓ | +1.9 / +2.8 ✓ | +0.3 / +0.9 ✓ |

Weak points in these results (**M**):

- berlin C3 after: one of 3 seeds gives -1.4 dB (range -1.4 to +2.0).
- berlin C6 still fails. I did not change its drone bass.
- C9 after: eye-q hat +3.5 dB, harthouse open hat +3.6, harthouse sequence -3.4 (1 seed each).
  tdj stab gives +1.0 and fails.
- C7 after: 1 seed, one 2-second window, in eye-q, tdj and shingo. Each had 3 or more tones.

Widest ranges (minimum to maximum, n = 3):

| Value | Range |
|---|---|
| berlin C5 before | -18.2 to -8.3 |
| berlin C3 before | -12.6 to -5.5 |
| berlin C5 after | +1.1 to +7.1 |
| logic C1 before and after | -5.2 to -2.3 |
| logic C3 after | +0.7 to +3.4 |
| harthouse C1 before | -34.3 to -31.6 |

**Cost of changes 1–6 (M).** The full mix gets quieter in the drop: eye-q -22.6 → -26.5 dB,
shingo -24.4 → -27.8, berlin -27.4 → -30.1. Other styles change by less than 1 dB. Peaks are
-4.3 to -12.4 dBFS. Change 11 restores loudness.

## 1. Pad: chord and level

**Measured now.** The pad plays one note: its peaks are harmonics of one root (eye-q, tdj, berlin;
1 seed each). It is louder than the kick in eye-q (+5.3 dB) and shingo (+3.9 dB).

**Best fix without engine change (tested).** Set the pad to `FM`. The composer already writes the
chord, and the engine plays it for FM (`engine-mix.cpp:343`). Files: `profiles/*.prof`, `[inst pad]`.

```
type = FM
mod_ratio = 100
mod_level = 62
mod_rate = 99 99 99 40
mod_env  = 99 99 99 0
car_ratio = 100
car_rate = 50 99 99 35      # tdj (gated pad): 80 99 99 50
car_env  = 99 99 99 0
feedback = 6
```

Keep `volume`, `reverb`, `chorus`, then apply the level table below. Delete each `pad.*` line in
`[vary]`; the profile check rejects it for FM.

| Cost | Value |
|---|---|
| Sound | loses the Juno filter, PWM and LFO; darker (**M**: much less above 2.5 kHz) |
| Level | 0.3 to 16.6 dB quieter than the Juno pad at the same `volume` (**M**) |
| CPU | not measured |

Rejected: chord notes on other tracks. All 8 tracks are in use (**R**).

**Fix with engine change:** change 13.

**Level.** See the [tested values](#tested-profile-values). **Checks:** C2, C3, C7.

## 2. Bass

**Measured now.** At 60–120 Hz the bass is 33 dB (harthouse), 29 dB (shingo), 16 dB (eye-q) and
12 dB (tdj) under the kick. In harthouse the strongest bass peaks are near 30 Hz.

**Cause (R).** The `MONO` sub-oscillator plays one octave down (`SUB` 00–54) or two (55–FF). The
default is 40. A low `CUTOFF` removes most of the rest.

**Change.** `SUB = 00` in eye-q, harthouse, shingo, tdj. Raise `CUTOFF`, `volume` and part `vol`
as in the table. Engine work: no. **Result (M):** the 60–120 Hz level rises by 8 dB (eye-q),
14 dB (harthouse) and 15 dB (shingo) from `SUB` and `CUTOFF` alone. **Checks:** C1, C6.

For berlin-school, lower `SUB` in the `POLY` drone bass and raise its level. Not tested.

## 3. Lead and main sequence above the pad

**Measured now.** The lead is 1 to 11 dB under the pad in all 5 styles that play both. The
berlin sequence is 11.5 dB under its pad.

**Change.** Changes 1 and the lead and sequence values in the table. Profile only.
**Checks:** C3, C5.

## 4. Breakdown under the drop

**Measured now.** The breakdown is louder than the drop in eye-q (+2.5 dB), shingo (+4.6) and
berlin (+4.3).

**Cause (R).** The breakdown raises `pad_vol` and `reverb_wet`.

**Change.** Lower `pad_vol`, `lead_vol` and `reverb_wet` in `[section breakdown]` as in the table.
Profile only. **Check:** C4.

## 5. Reverb amount

**Measured now.** Reverb and delay add 7.4 dB (drop) and 10.0 dB (breakdown) to berlin-school.

**Change.** `reverb_wet = 60` in all berlin sections; `80` in the eye-q and shingo breakdowns; pad
sends down with the pad volume. Profile only. **Check:** C8.

## 6. Pan

**Measured now.** All dry parts are in the centre (hat: 0.1 dB between left and right).

**Change.** `pan = A0` for hat, open hat and stab; `pan = 60` for sequence. Kick, bass, clap, lead
stay at 80. Profile only. **Check:** C9. **S** [s097]: keep low parts central.

## Tested profile values

All values are hex. "→" shows old and new. All six styles also get the pan values of change 6 and
the FM pad of change 1.

| Style | Change |
|---|---|
| eye-q | pad `volume` 5C→25, `reverb` 80→33, `chorus` 90→39; lead `volume` 68→83; bass part `vol` 60→72; bass `SUB` 70→00, `CUTOFF` 3C→50; hat `volume` 40→80; breakdown `pad_vol` 70→50, `reverb_wet` B0→80 |
| harthouse | bass `volume` 90→FF, `SUB`→00, `CUTOFF` 38→50, `SUSTN`→A0; bass part `vol` 68→7F; kick `volume` E0→B0 |
| logic | pad `volume` 50→40, `reverb` 60→4C, `chorus` 70→59; lead `volume` 58→B0; breakdown `pad_vol` 68→48 |
| shingo-nakamura | pad `volume` 54→35, `reverb` 80→51, `chorus` 80→51; lead `volume` 84→5D, `reverb` 68→4A, `delay` 38→28; bass `volume` 98→FF, `SUB` 50→00, `CUTOFF` 30→48; bass part `vol` 64→7F; hat `volume` 38→70; breakdown `pad_vol` 64→40, `lead_vol` 6C→60, `reverb_wet` A8→80 |
| tdj | pad `volume` 5C→CC, `car_rate` 80 99 99 50; bass `volume` 98→FF, `SUB`→00; bass part `vol` 68→7F; stab part `vol` 58→48; breakdown `pad_vol` 6C→50 |
| berlin-school | pad `volume` 58→2C, `reverb` A0→50, `chorus` A0→50; sequence `volume` 78→FF, part `vol` 40→58; lead `volume` 58→6F; breakdown `pad_vol` 68→48; `reverb_wet` 60 in all 4 sections |

**J.** Treat these as a first balance. Nobody has listened to them.

The `radio` profile is not in this work. It has the same `POLY` pad.

## 7. Instrument EQ (code)

**Files:** `src/core/radio.cpp` (`make_instrument`), `src/gen/profile.h`, `src/gen/profile.cpp`,
`docs/PROFILES.md`. Add profile keys for the engine's 3-band EQ. Engine work: no.

| Part | EQ | Source |
|---|---|---|
| pad | low cut 300 Hz; bell -5 dB at 3.5 kHz | S [s121] (300 Hz, 5 dB), J (3.5 kHz) |
| lead, sequence, stab | low cut 150 Hz | J; S [s135] gives 60–80 Hz as the minimum |
| clap, hats, riser | low cut 200 Hz (hats 2 kHz) | S [s112], J |
| bass | low cut 35 Hz | S [s102] |
| kick | low cut 30 Hz | S [s102] |

**Check:** for the pad alone, the 20–120 Hz band is 30 dB or more under its total. For bass and
kick alone, a measurement below 30 Hz is 20 dB or more under the total.

## 8. Reverb and delay feed (code)

**Files:** `src/core/radio.cpp` (`apply_patch`), profile format. Engine work: no.

| Setting | Value | Source |
|---|---|---|
| reverb input low cut | 200 Hz | J; S [s094] gives 100–220 Hz on the returns |
| reverb input high cut | 6 kHz | J; S [s094] gives 10, 5 and 3 kHz by depth, 6.6 kHz on the reverb bus |
| delay input low and high cut | 200 Hz, 4 kHz | S [s093] |
| reverb pre-delay | 25 ms (now about 19 ms) | S [s094], S [s126] |

**Check:** subtract a render with the returns off from a normal render. In the difference, the
levels below 150 Hz and above 8 kHz are 20 dB or more under its total.

## 9. Bass notes off the kick (profile)

**Now (R).** 2 of 3 eye-q bass patterns and 3 of 3 logic patterns have a note on step 1 of the bar.

**Change.** In `[part bass]`, start eye-q and logic patterns with `-.` and put notes on steps 3, 7,
11, 15. Keep one on-beat pattern at most. Engine work: no. **S** [s104], [s105].

**Check:** for the bass alone, the RMS in the first 16th of each beat is 6 dB or more under the
RMS in the third 16th.

## 10. Pumping

**Engine change (best).** Add a sidechain detector input to the bus compressor, and a group or
duck send, so the kick ducks bass, pad and reverb return. Files:
`engine/native/effects/modules/bus-comp.h`, `engine-buses.cpp`, `fx-bus.h`.

**Without engine change (code).** The composer writes volume effects per step on the pad and bass
tracks. The generator has 2 effect slots and no volume effect now. Files: `src/gen/unit.h`,
`composer.cpp`, `radio.cpp`. Not tested.

| Setting | Value | Source |
|---|---|---|
| depth, normal | about 3 dB | S [s102] |
| depth, pumping styles (shingo, tdj) | 6 dB or more | J (depth); S [s043], S [s080] (sidechain, no depth given) |

**Check:** for the pad alone, the first 16th of a beat is 3 dB or more under the third.

## 11. Loudness (code)

**Files:** `src/core/radio.cpp` (`setup_project`). Set the limiter pre-gain above ×1, per profile.
Engine work: no.

**Check:** loudest section -14 to -10 LUFS short-term (J; the upper limit is S [s136]); no sample
above -1 dBFS (S [s135]). The engine limiter has no fixed ceiling, so the peak check is necessary.

## 12. Kick in key (code)

**File:** `src/gen/composer.cpp` (`KICK_NOTE`). Choose the kick note from the key
(S [s105], S [s114]), inside 40–65 Hz (J). **Check:** the strongest peak of the kick
alone is within 50 cents of the key root or fifth.

## 13. Chord on the virtual-analog synths (engine)

**Files:** `engine/native/engine-mix.cpp:341-343` and `startVaVoice`; `audio-engine.h:755`.

**Design (J, from reading the code).** Keep up to 4 voice instances for a `POLY` track
(`vaVoices` holds 1 now). Start each at root plus the chord offset. Sum them and scale by
1/√n, as the sample voices do. The MACRO source already runs up to 4 notes
(`macro-source.h:12`).

**Cost.** Up to 4 times the CPU of one `POLY` voice. Not measured. The engine is a separate
repository; `engine.pin` must change.

**Gain over change 1:** the Juno filter, PWM and LFO stay. **Check:** C7.

## Other changes, lower priority

| Change | File | Engine work |
|---|---|---|
| A crash is not played in sections that use the second sequence (**R**; in harthouse drops). | `src/gen/composer.cpp` (stabs and crash block) | no |
| Swing 55–60 % for logic (S [s113]) | composer | no |
| Stereo-linked limiter | engine limiter | yes |
| Piano or vocal samples for shingo and tdj | `radio.cpp`, sample files with a licence | no |

## Base of these results

The measurements use `main`, with the `MONO` engine before Mz101 and without the Frankfurt harmony
changes. Measure the bass values again on the Mz101 engine before you use them.

## Method of the measurements

| Item | Value |
|---|---|
| Program | a copy of the repository outside it, with a solo switch and a "returns off" switch |
| Engine | `e4ba3bb21d3c65828fdb7b0987b6cd550b8adc20` (`engine.pin`), 48 kHz, 16-bit output of the player |
| Solo | note-ons of other parts become note-offs; their step effects are removed |
| Seeds | 1, 2, 3 |
| Length per render | 230 s; berlin 400 s; tdj 200 s |
| Sections | all units of the first drop and of the first breakdown |
| Level | RMS of left and right power, dBFS; bands from 8192-point Hann FFT frames |

Limits of the method:

- RMS is not loudness. Short sounds (hats, claps) read low.
- The limiter is not linear. The parts do not add up exactly to the mix.
- I did not listen to any render.
- The scratch program and scripts are not committed.

[s043]: https://magneticmag.com/2024/05/how-it-was-made-shingo-nakamura-underneath/
[s080]: https://www.avid.com/resource-center/how-to-make-trance-plucks
[s084]: https://www.soundonsound.com/techniques/5-biggest-mixing-mistakes-and-how-avoid-them
[s093]: https://www.soundonsound.com/techniques/creating-sense-depth-your-mix
[s094]: https://www.soundonsound.com/techniques/how-create-depth-field-your-mixes
[s097]: https://www.musicradar.com/tutorials/music-production-tutorials/the-lower-the-instrument-in-pitch-the-closer-to-the-centre-of-the-stereo-image-it-should-be-placed-how-to-pan-like-a-pro-and-spread-your-mix-across-the-stereo-image
[s102]: https://www.soundonsound.com/techniques/mix-tips-kick-bass
[s104]: https://www.musicradar.com/how-to/how-to-program-drums-and-bass-to-work-well-together
[s105]: https://www.musicradar.com/tuition/tech/how-to-tune-your-kick-and-bass-to-stop-them-from-clashing-639140
[s112]: https://www.musicradar.com/how-to/how-to-recreate-classic-analogue-drum-sounds-in-your-daw-and-with-hardware
[s113]: https://www.attackmagazine.com/technique/beat-dissected/driven-909/
[s114]: https://www.attackmagazine.com/technique/tutorials/how-to-tune-kick-snare-tom-drum-samples/
[s121]: https://www.soundonsound.com/techniques/creating-using-synth-pad-sounds
[s126]: https://www.soundonsound.com/techniques/mix-rescue-strong-arrangements
[s127]: https://www.musicradar.com/tuition/tech/creating-a-club-track-10-mix-and-arrangement-tips-175793
[s132]: https://www.cambridge.org/core/product/A0748DBC5425594BE0F95D9AE0676DDC/core-reader
[s135]: https://www.soundonsound.com/techniques/crafting-loud-mixes-sound-great
[s136]: https://www.soundonsound.com/techniques/ian-shepherd-loudness-dynamics
