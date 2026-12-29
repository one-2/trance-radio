# Harthouse: early 1990s Frankfurt, hard minimal acid

Common rules: [mix-and-space.md](mix-and-space.md). Labels: [README.md](README.md).

**Summary.** The TB-303 craft is well sourced. The label's own mix practice is not. No page gives
Harthouse drum or mix settings.

## 1. Context and reference records

| Fact | Label |
|---|---|
| Label from 1992. A harder form of trance, part of the "Sound of Frankfurt". | S [s016]; S [s041] |
| Harthouse released the harder music of the Eye Q family. | S [s003] |
| Acts: Hardfloor, Cybordelics, Der Dritte Raum, Resistance D (Maik Maurice, Pascal F.E.O.S.). | S [s016] |
| Oliver Lieb (Spicelab): long instrumental tracks; an album in nine days; liked the Roland Juno-106 and Pearl Syncussion. | S [s020] |
| Roman Flügel: favourite gear Roland MKS-80 and Korg MS-20. The Ensoniq ASR-10 was the studio centre for about 15 years; it is no longer in use. This page does not name Harthouse. | S [s024] |
| Flügel: give attention to the low end, separate kick and bass, use gentle EQ, reuse the delay and reverb chain. | S [s026] |

| Reference record | Note | Label |
|---|---|---|
| Hardfloor, "Acperience" (1992) | concise TB-303 use; explores the range of the 303 | S [s016] (concise), S [s042] (range); S [s028] names it as an acid example |
| Cygnus X, "Superstring" | early trance | S [s042] |

## 2. Sound design

### Acid line (ACID)

| Rule | Label |
|---|---|
| Pattern of 16 steps or fewer. A 12-step pattern over 4/4 is a classic method. | S [s027] |
| Saw or square. | S [s027] |
| Resonance at two thirds or more. | S [s027] |
| Start with cutoff low. Set envelope modulation and decay. Open slowly. | S [s027], S [s028] |
| Accent raises level and envelope. Use slides and octave jumps. Do not overdo them. | S [s027] |
| Distortion and delay are usual. Use little reverb. | S [s027] |
| Give each 303 layer one role: sub, lead, percussion or background. | S [s028] |

**J.** With two acid lines, keep them one octave or more apart. Pan one left and one right. Open
their filters at different times.

### Drums and bass

| Part | Guide | Label |
|---|---|---|
| Kick | sine-like body with a falling pitch sweep | S [s109] |
| Kick | hard, some overdrive, short decay (trance) | S [s129] |
| Kick | 40–50 Hz is the usual best point | S [s112]; see the disagreement in mix-and-space §2 |
| Clap | on beats 2 and 4 | S [s129] |
| Hats | noise, high-pass 2 kHz or more; closed 200 ms or less; open near 1000 ms | S [s112] |
| Bass | offbeat, short release | S [s104] |

**M.** The present bass is almost only sub. At 60–120 Hz it is 33 dB under the kick. The bass is
`MONO` with a default sub-oscillator one octave down (**R**). Tested values: `SUB = 00`,
`CUTOFF = 50`, `SUSTN = A0`, `volume = FF`, part `vol = 7F`, kick `volume = B0`.

## 3. Arrangement

| Item | Guide | Label |
|---|---|---|
| Form | intro, build, drop, breakdown, build, drop | J |
| Energy | from filter and pattern changes, not from chords | J |
| Harmony | one chord or two, phrygian or minor | J; no source |
| Build | filter opens, snare roll, noise riser | S [s128], S [s130] |
| Snare roll | rising velocity, rising filter; stop before the drop | S [s115] |
| Breakdown | short | J; no source |
| Tempo | 138–144 BPM | J; no source |

`docs/PROFILES.md` says the breakdowns are 8–16 bars. No opened page gives this number.

## 4. Mix

| Order | Part | Target |
|---|---|---|
| 1 | kick | reference; very loud |
| 2 | main acid line | about 6 dB under the kick |
| 3 | bass | within 9 dB of the kick at 60–120 Hz |
| 4 | clap, open hat, second acid line | clear, panned |

Keep the drop dry. **M:** the reverb adds 0.1 dB in the drop. Keep that.

## 5. What our generator does now, and what differs

| Item | Now | Guide | Label |
|---|---|---|---|
| Bass against kick, 60–120 Hz | -33.2 dB | -9 dB or more | M |
| Bass energy, 20–60 Hz against 60–120 Hz | +11.4 dB | 0 dB or less | M |
| Acid line against kick, total level | about -6 dB | keep | M |
| Pan | all centre | acid lines left and right | R |
| Crash in the drop | set in the profile but not played: the second line takes the same track | free the crash | R |
| Pad | one note | chord (it plays in the breakdown only) | R |

On the scratch copy the tested bass values gave -8.3 dB against the kick and -4.5 dB for
20–60 against 60–120 Hz (**M**, n = 3).

[s003]: https://threadsradio.com/post/ralf-hildenbeutel-eye-q-earth-nation-and-frankfurts-90s-trance-scene
[s016]: https://ucm.one/en/music-labels/harthouse/
[s020]: https://chaoscontrol.com/?p=581
[s024]: https://dynaudio.com/magazine/2016/november/studio-master-roman-fluegel
[s026]: https://www.musicradar.com/news/roman-flgel-on-his-production-philosophy-and-why-he-still-wants-a-moog
[s027]: https://www.musicradar.com/news/producers-guide-to-the-roland-tb-303-and-clones
[s028]: https://articles.roland.com/beyond-acid-pushing-the-tb-303-into-new-sonic-territory/
[s041]: https://edmidentity.com/2023/12/13/germanys-trance-legacy-from-berlin-to-frankfurt/
[s042]: https://articles.roland.com/listening-guide-essential-early-trance/
[s104]: https://www.musicradar.com/how-to/how-to-program-drums-and-bass-to-work-well-together
[s109]: https://www.soundonsound.com/techniques/practical-bass-drum-synthesis
[s112]: https://www.musicradar.com/how-to/how-to-recreate-classic-analogue-drum-sounds-in-your-daw-and-with-hardware
[s115]: https://www.musicradar.com/how-to/how-to-create-the-ultimate-snare-roll-build-up
[s128]: https://www.musicradar.com/how-to/build-up-break-down
[s129]: https://www.musicradar.com/tuition/tech/26-trance-tips-34006
[s130]: https://mtosmt.org/issues/mto.21.27.2/mto.21.27.2.smith.pdf
