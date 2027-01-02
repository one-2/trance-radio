# Mix and space: common rules for all styles

Read this file first. Each style file adds its own targets.
The labels are in [README.md](README.md): **S** source, **J** my judgement, **M** measured, **R** read in the code.

## 0. What the render shows now

The pad is too loud. The bass is too quiet in the range that small speakers play.

| Measured fact (drop section, before any change) | eye-q | harthouse | logic | shingo | berlin | tdj |
|---|---|---|---|---|---|---|
| Pad level minus kick level, dB | **+5.3** | no pad | -6.2 | **+3.9** | no kick | -1.6 |
| Lead level minus pad level, dB | **-10.8** | no lead | **-8.1** | -1.2 | -6.2 | -2.6 |
| Bass minus kick at 60–120 Hz, dB | **-15.9** | **-33.2** | -4.4 | **-29.1** | no kick | -12.2 |
| Breakdown minus drop, full mix, dB | **+2.5** | -11.1 | -6.0 | **+4.6** | +4.3 | -2.6 |

**M.** n = 3 seeds per style. Each value is the median. The method and the ranges are in
[CHANGES.md](CHANGES.md#method-of-the-measurements).

What this means (**J**):

- The pad covers the melody in all 5 styles that play both (the lead is below the pad).
- In eye-q and shingo the pad is also louder than the kick.
- The bass has most of its energy below 60 Hz in harthouse, shingo and berlin.
  The sub-oscillator causes this (**R**, **M**).
- In 2 dance styles the breakdown is louder than the drop. The drop then has no impact.

## 1. Level order

Decide the order of importance first. Mix to that order.

| Rule | Label |
|---|---|
| Make a clear order of lead parts and backing parts. An unclear order causes tonal imbalance. | S [s084] |
| Rank the parts by importance. Balance the densest section first. | S [s082] |
| Start with kick and bass at an equal contribution. | S [s084] |
| Current practice usually keeps a pad far in the background, only just audible. | S [s121] |
| Separation starts in the arrangement: register, transposition, fewer notes, envelopes. | S [s082] |
| Use fewer parts. Do not make every sound big: a big track needs contrast. | S [s134] |
| Fix the arrangement and the sound choice before the processing. | S [s135] |

Targets that a program can check (**J**, anchored on the sources above):

| Order in a dance drop | Target |
|---|---|
| 1. Kick | reference, 0 dB |
| 2. Bass | 60–120 Hz level: 9 dB under the kick, or louder |
| 3. Lead or main sequence | at or above the pad |
| 4. Pad | total level: 4 dB or more under the kick |
| 5. Stab, second line | under the lead |

Exception: in `shingo-nakamura` the pad is a featured part. In `berlin-school` the sequence is the reference.

## 2. Frequency slots

Give each low-frequency range to one part.

| Range | Owner | Other parts | Source |
|---|---|---|---|
| below 30–40 Hz | nothing | cut it | S [s102]; S [s137] says 25–30 Hz |
| 40–60 Hz | kick (or a sub bass, never both) | cut | S [s084] says kick only below 50 Hz |
| 60–100 Hz | bass | cut | S [s084] |
| above 100 Hz | snare body, then the musical parts | — | S [s084] |
| 200–500 Hz | the crowded range: keep few parts here | dip backing parts | J (range); S [s126] warns of too much low midrange; S [s083] gives a clash at 500 Hz as an example |
| 2–5 kHz | lead presence | dip the pad 4–6 dB at 3–4 kHz | J (owner); S [s121] (pad dip) |
| above 8 kHz | hats, air | low-pass what does not need it | J (8 kHz, owner); S [s083] (low-pass) |

The sources disagree on the kick:

| Source | Kick position |
|---|---|
| S [s112] | oscillator 30–70 Hz, best at 40–50 Hz |
| S [s125] | weight near 100 Hz, roll off the sub |
| S [s102] | punch at 70–90 Hz, cut near 180 Hz |
| S [s107] | cut near 98 Hz (warehouse techno) |

**M.** The generator kick has its energy at 60–120 Hz. At 20–60 Hz it is 16 dB or more lower
(eye-q, harthouse, logic, shingo, tdj). **J.** This is acceptable. Then the bass must also live at
60–120 Hz and must play between the kicks.

### Low cuts for parts that are not kick or bass

| Rule | Label |
|---|---|
| High-pass most sources at about 70 Hz, 12 dB per octave. | S [s082] |
| Give a less important part more low cut. | S [s082] |
| High-pass pads gently from about 300 Hz. Little pad energy below 200 Hz helps. | S [s121] |
| Cut other parts below 60–80 Hz, more in a busy mix. | S [s135] |
| Also filter the effect returns. | S [s126], S [s134] |

**R.** The engine has an instrument EQ. The generator does not set it. CHANGES item 7 adds it.

## 3. Masking

| Rule | Label |
|---|---|
| Cut the less important part where two parts meet. Do not boost the important one first. | S [s082] |
| Use opposite EQ moves on two parts that meet. | S [s082] |
| Do not use ducking as the first fix. | S [s082] |
| Kick and bass: if one is deep, make the other one punchier and higher. | S [s105], S [s102] |
| Put the bass on the offbeats, between the kicks. | S [s104], S [s105], S [s129], S [s134] |
| Move a clashing bass note up one octave. | S [s105] |
| Tune the kick to the key. | S [s105], S [s114] |

**R.** The kick plays one fixed note in every key (`src/gen/composer.cpp`, `KICK_NOTE`).

### Ducking

| Source | Value |
|---|---|
| S [s102] | about 3 dB sounds natural; more sounds like pumping |
| S [s089] | French house pumping: threshold near -25 dB, ratio 16:1 or more; not every part is ducked |
| S [s101] | duck the reverb return from the dry part |

One related method is not ducking. A gate on the bass opens when the kick plays. It tightens the two
parts and works only when they play together (S [s103]). **J:** do not use it with an offbeat bass.

**R.** The engine has no sidechain. The generator gates the pad with a pattern. CHANGES item 12 adds
a real sidechain.

## 4. Mono, width and pan

| Rule | Label |
|---|---|
| Keep the lowest parts in the centre. A lower pitch goes nearer to the centre. | S [s097], S [s134] |
| Do not use pan as the only separation. It fails in mono. | S [s082] |
| Keep synths mono unless they need width. Spread mono sounds across the field. | S [s083], S [s098] |
| Pads can be wide. | S [s121] |
| Move the pad to the sides to free the centre. | S [s099], S [s126] |
| Check the mix in mono. Clubs often play in mono. | S [s097], S [s125] |

**M.** In the berlin-school drop the side signal is louder than the mid signal (+2.7 dB).
**J.** A mono system then loses much of the pad.

**R.** The profile has a `pan` key. No profile sets it. All dry parts are in the centre.

Pan plan (**J**, based on [s097] and [s113]). Profile values: 80 is the centre.

| Part | Pan |
|---|---|
| kick, bass, clap, lead | 80 |
| hat, open hat | A0 (right) |
| sequence | 60 (left) |
| stab or second line | A0 (right) |
| pad | 80; the chorus gives its width |

**R.** The ping-pong delay sums its input to mono. It drops the pan of the source.

## 5. Depth: front and back

A distant part is quieter, duller and wetter.

| Rule | Label |
|---|---|
| Distant: less level, less top, less low end below 150–200 Hz. | S [s093] |
| A low-pass filter pushes a part back. | S [s082], S [s096] |
| Further: more reverb, shorter pre-delay, more tail against the early reflections. | S [s082]; S [s094] disagrees: longer pre-delay for further layers |
| Lead vocal: pre-delay 50–100 ms keeps it in front. | S [s095]; S [s093] says 90–110 ms; S [s126] says 50 ms; J for a synth lead |
| All reverbs: 10 ms pre-delay or more. | S [s126] |
| Three depths from one reverb: near 0 ms and 10 kHz high cut; middle 25 ms and 5 kHz; far 50 ms and 3 kHz. | S [s094] |
| Return low cut 100–220 Hz, higher for further layers. | S [s094] |
| A bright pad is hard to push back. A warm pad needs no reverb. | S [s093], S [s121] |

Depth plan (**J**):

| Depth | Parts | Reverb send |
|---|---|---|
| Front, dry | kick, bass, open hat | 00 |
| Near | clap, hats, lead | low |
| Middle | sequence, stab | medium |
| Back | pad, riser, crash | highest, with high cut and low cut on the return |

## 6. Sends: reverb, delay, chorus

| Rule | Label |
|---|---|
| Put less low end into the reverb. The kick takes very little reverb. | S [s096] |
| Cut the highs of reverb and delay returns. | S [s084], S [s096] |
| Delay return: cut above 4 kHz and below 200 Hz. | S [s093] |
| Time the tail so it ends before the next snare. | S [s096] |
| Use delay with less density than reverb. | S [s083] |
| Use few sends. One dance remix used one reverb and one tempo delay. | J (rule); S [s085] (example) |
| Big reverbs on pads and vocals are usual in trance. | S [s134] |
| The classic trance synth sound is detuned saws with a very large reverb. | S [s129] |

The sources disagree on the amount of reverb. Two pages want large trance
reverbs (S [s134], S [s129]). One page says a warm pad needs none (S [s121]). Student mixes often
have reverbs that are too bright (S [s084]). **J:** keep the large size in breakdowns. Cut the lows
and highs of the return. Lower the send in drops.

**R. Important engine behaviour.** The sends are taken before the instrument volume. If you lower
`volume` only, the reverb stays as loud as before. Change `volume`, `reverb`, `delay` and `chorus`
by the same number of dB. Note velocity (`vol`, `pad_vol`) changes the sends too.

**M.** Level that the reverb and delay add to the full mix (n = 3):

| Style | Drop | Breakdown |
|---|---|---|
| berlin-school | +7.4 dB | +10.0 dB |
| eye-q | +2.1 dB | +5.3 dB |
| shingo-nakamura | +1.6 dB | +4.6 dB |
| logic | +0.1 dB | +2.3 dB |
| tdj | +0.4 dB | +1.5 dB |
| harthouse | +0.1 dB | +0.5 dB |

Target (**J**): drop +3 dB or less, breakdown +6 dB or less.

## 7. Headroom and loudness

| Rule | Label |
|---|---|
| Channel level near -18 dBFS. Master peaks below -3 dBFS in the loudest part. | S [s084] |
| The sound with the highest peaks reaches -12 to -18 dBFS. Set the others relative to it. | S [s087] |
| Do not compress or limit the master while you mix. | S [s084] |
| Loudest section: -10 LUFS short-term or less. Streaming uses -14 LUFS integrated. | S [s136], S [s137] |
| Mastering limiter: 3–6 dB of reduction. | S [s134] |

**M.** Drop peaks are -3.8 to -13.6 dBFS. There is headroom. I did not measure LUFS.

**J.** First fix the balance. Then add loudness with the limiter pre-gain (CHANGES item 13).

## 8. Arrangement rules that protect space

| Rule | Label |
|---|---|
| Remove repeats and hold layers back, so the build has something to add. | S [s126] |
| Change something every 4 or 8 bars. Use 16-bar blocks. | S [s127], S [s129] |
| Make the breakdown a few dB quieter. Remove kick, bass and hats. | S [s127] |
| Breakdowns remove layers and get quieter. Effects concentrate there. | S [s132] |
| A build raises energy, stops for one beat to one bar, then drops. | J |

## 9. Not checked

- I did not listen to any audio. All judgements come from sources, code and measurements.
- No paid textbook was open. See [README.md](README.md#what-is-thin-or-missing).
- I did not measure LUFS, phase correlation or masking with a hearing model.

[s082]: https://www.soundonsound.com/techniques/how-achieve-better-separation-your-mixes
[s083]: https://www.soundonsound.com/techniques/making-space-your-mix
[s084]: https://www.soundonsound.com/techniques/5-biggest-mixing-mistakes-and-how-avoid-them
[s085]: https://www.soundonsound.com/techniques/mix-rescue-dance-track
[s087]: https://www.soundonsound.com/techniques/gain-staging-your-daw-software
[s089]: https://www.soundonsound.com/techniques/side-chain-compression-reason
[s093]: https://www.soundonsound.com/techniques/creating-sense-depth-your-mix
[s094]: https://www.soundonsound.com/techniques/how-create-depth-field-your-mixes
[s095]: https://www.soundonsound.com/techniques/3d-mixing-giving-your-mixes-more-space
[s096]: https://www.soundonsound.com/techniques/using-reverb-delay
[s097]: https://www.musicradar.com/tutorials/music-production-tutorials/the-lower-the-instrument-in-pitch-the-closer-to-the-centre-of-the-stereo-image-it-should-be-placed-how-to-pan-like-a-pro-and-spread-your-mix-across-the-stereo-image
[s098]: https://www.soundonsound.com/techniques/classic-stereo-widening
[s099]: https://www.attackmagazine.com/technique/tutorials/creating-a-3d-mix-with-width-and-depth/
[s101]: https://www.attackmagazine.com/technique/tutorials/compressing-reverbs-for-clarity/
[s102]: https://www.soundonsound.com/techniques/mix-tips-kick-bass
[s103]: https://www.soundonsound.com/techniques/low-down-0
[s104]: https://www.musicradar.com/how-to/how-to-program-drums-and-bass-to-work-well-together
[s105]: https://www.musicradar.com/tuition/tech/how-to-tune-your-kick-and-bass-to-stop-them-from-clashing-639140
[s107]: https://www.attackmagazine.com/technique/tutorials/warehouse-rolling-techno-bass/
[s112]: https://www.musicradar.com/how-to/how-to-recreate-classic-analogue-drum-sounds-in-your-daw-and-with-hardware
[s113]: https://www.attackmagazine.com/technique/beat-dissected/driven-909/
[s114]: https://www.attackmagazine.com/technique/tutorials/how-to-tune-kick-snare-tom-drum-samples/
[s121]: https://www.soundonsound.com/techniques/creating-using-synth-pad-sounds
[s125]: https://www.soundonsound.com/techniques/secrets-house-trance
[s126]: https://www.soundonsound.com/techniques/mix-rescue-strong-arrangements
[s127]: https://www.musicradar.com/tuition/tech/creating-a-club-track-10-mix-and-arrangement-tips-175793
[s129]: https://www.musicradar.com/tuition/tech/26-trance-tips-34006
[s132]: https://www.cambridge.org/core/product/A0748DBC5425594BE0F95D9AE0676DDC/core-reader
[s134]: https://www.soundonsound.com/techniques/increasing-loudness-dance-music-production
[s135]: https://www.soundonsound.com/techniques/crafting-loud-mixes-sound-great
[s136]: https://www.soundonsound.com/techniques/ian-shepherd-loudness-dynamics
[s137]: https://www.soundonsound.com/techniques/diy-mastering-made-easy
