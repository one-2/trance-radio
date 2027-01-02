# Berlin School: long changing sequences over drones

Common rules: [mix-and-space.md](mix-and-space.md). Labels: [README.md](README.md).

**Summary.** This style has the best primary sources. They describe the method and the instruments.
They give few mix numbers.

## 1. Context and reference records

| Fact | Label |
|---|---|
| Tangerine Dream used the VCS3, Mellotron and Moog modular. Tape machines gave delay. A phaser. | S [s053] |
| Before 1980 much of the music is sequencer loops in one key, few harmony changes, long improvisation. | S [s054] |
| Sequence lengths started at 6 or 10 notes, later 64. | S [s054] |
| Franke: knob-tuned pitch, chained sequencers of 4 or 8 bars, control rows for filter and level. | S [s055] |
| Schulze: Moog 24 dB filter and oscillator drift. A good idea may need only three tracks. | S [s056] |
| Schulze's first sequencer had 3 × 8 steps (1974). | S [s060] |
| Schulze: improvise for hours, then edit to a piece of about 20 minutes. Long pieces evolve from drones. | S [s059], S [s058] |
| Schulze: one sequencer drives short sequencers to change harmony. | S [s059] |
| Schulze sometimes brings the bass drum in last. He builds slowly, wants the bass felt, plays in stereo, at moderate level. | S [s059] |
| Schulze: record a groove, add a floating Moog sequence and string washes, then remove parts. | S [s057] |
| Göttsching recorded "E2-E4" in one take: one hour, two chords, no edits, no EQ. | S [s066], S [s068] |
| Göttsching used a tape delay of about 370 ms and played in time with it. | S [s068] |
| Tangerine Dream today: agree on a key and tempo, then improvise. Slower for ambient. | S [s064] |

| Reference record | Label |
|---|---|
| Tangerine Dream, "Phaedra" (1974), "Rubycon" (1975), "Stratosfear" | S [s053] |
| Klaus Schulze, "Timewind", "Moondawn", "Mirage" | S [s057] |
| Manuel Göttsching, "E2-E4" | S [s066] |

## 2. Sound design

| Part | Engine choice | Guide | Label |
|---|---|---|---|
| Main sequence | MONO | saw and pulse into a low-pass; envelope decay 50 in the example, no sustain; 24 dB slope, short decay | S [s069]; J (slope, short) |
| Main sequence | — | synced delay with high mix and feedback | S [s069] |
| Main sequence | — | turn filter and envelope while it plays | S [s069], S [s055] |
| Second sequence | MONO | other length, other speed | S [s067] |
| Sequencer | — | 3 rows × 16 steps; rows can differ in length and speed; forward, back, pendulum, random; live transposition | S [s067] |
| Strings | POLY or FM pad | detune with delay, or detune with chorus, to thicken | S [s059] (delay), S [s119] (chorus) |
| Solo | MONO with portamento | Minimoog role; oscillators can sit in fifths | S [s059] |
| Drone | POLY | low, long attack and release | J |

## 3. Arrangement

| Item | Guide | Label |
|---|---|---|
| Drums | none in this profile. Schulze sometimes adds bass drum last. | S [s059] |
| Harmony | one key for long periods, few changes; a change is an event | S [s054]; J (event) |
| Form | slow build; long middle, slow close, no drop | S [s058], S [s059] (slow build from drones); J (rest) |
| Method | add layers, then remove layers | S [s057] |
| Tempo | 96–116 BPM | J; no source gives a range |

## 4. Mix

The sequence is the main voice (**J**).

| Order | Part | Target |
|---|---|---|
| 1 | main sequence | reference |
| 2 | solo | about the pad level or above |
| 3 | pad | at or under the sequence |
| 4 | drone bass | felt, not loud |

Stereo and dynamics: moderate level, no abrupt change (S [s059]). Ping-pong echo on the solo is
part of the sound (S [s057]). Keep the reverb large but filtered.

## 5. What our generator does now, and what differs

| Item | Now | Guide | Label |
|---|---|---|---|
| Sequence against pad | -11.5 dB (the pad covers it) | 0 dB or more | M |
| Lead against pad | -6.2 dB | 0 dB or more | M |
| Reverb in drop | adds 7.4 dB | 3 dB or less | M, J |
| Stereo, side against mid, drop | +2.7 dB | below 0 dB | M, J |
| Energy above 2.5 kHz | almost none (-88 dB at 2.5–6 kHz) | open the filters late in the form | M, J |
| Drone bass | almost only sub, very quiet | lower `SUB`, raise level (not tested) | M, J |
| Transposition | by chord list | keep; add more sequencer directions | R; S [s067] |
| Pad chord | one note | chord, or keep one note as a true drone | R |

On the scratch copy the tested values gave: sequence +1.9 dB over pad, lead +0.8 dB over pad
(one of 3 seeds -1.4 dB), reverb +1.9 dB, side against mid -4.5 dB (**M**, n = 3).

[s053]: https://www.soundonsound.com/people/tangerine-dream-changing-use-technology-part-1-1967-1977
[s054]: https://www.soundonsound.com/people/tangerine-dream-changing-use-technology-part-2-1977-1994
[s055]: https://www.soundonsound.com/people/chris-franke-sequencer-king
[s056]: https://www.soundonsound.com/people/klaus-schulze
[s057]: https://www.muzines.co.uk/articles/klaus-schulze/10499
[s058]: https://www.muzines.co.uk/articles/klaus-schulze/2482
[s059]: https://www.muzines.co.uk/articles/klaus-schulze-on-composing/5918
[s060]: https://klaus-schulze.com/interv/in9601.htm
[s064]: https://www.musicradar.com/news/tangerine-dream-interview
[s066]: https://daily.redbullmusicacademy.com/2018/09/key-tracks-manuel-gottsching-e2-e4
[s067]: https://www.muzines.co.uk/articles/doepfer-maq16-3-midi-analogue-sequencer/5559
[s068]: https://www.redbullmusicacademy.com/lectures/manuel-gottsching
[s069]: https://www.musicradar.com/tuition/tech/how-to-create-a-berlin-school-sequence-using-moog-model-15-for-ipad-642640
[s119]: https://www.soundonsound.com/techniques/synthesizing-strings-pwm-string-sounds
