# Logic: early 1990s Frankfurt, trance to house and breakbeat

Common rules: [mix-and-space.md](mix-and-space.md). Labels: [README.md](README.md).

**Summary. I did not find a description of the sound of Logic Records trance releases.** The pages
describe the company and its chart acts. Treat the sound design below as my design, not as history.

## 1. Context and reference records

| Fact | Label |
|---|---|
| Logic Records was in Offenbach, near Frankfurt. Founders: Michael Münzing, Luca Anzilotti, Matthias Martinsohn. | S [s040] |
| The founding year is 1986 or 1988. The article is not sure. | S [s040] |
| The label was sold to BMG Ariola in 1994. | S [s040] |
| Artists: 16 Bit, Moses P, Snap!. Mark Spoon was a talent scout from 1991. | S [s040] |
| DJ Hell was an A&R manager there in the early 1990s. DJ Hell calls it a very commercial operation. | S [s031] |
| Snap! records: a strong melody, text fragments, a female singer and a rapper. | S [s040] |

`docs/PROFILES.md` gives 1989 as the founding year. [s040] does not agree.

Records from the same scene. The pages connect only Snap! with Logic:

| Record | Note | Label |
|---|---|---|
| Snap!, "The Power", "Rhythm Is a Dancer" | the label's chart act; pop dance | S [s031], S [s040] |
| Jam & Spoon, "Stella" (1992) | released on R&S; pads and vocals; Oberheim Xpander resonance sound | S [s042], S [s035] |

Jam El Mar used a TR-909, an Oberheim Xpander, a Roland JD-800 and a Roland System 700 kick
(S [s035]; S [s034] names only the Xpander). These pages do not connect this gear with Logic.

## 2. Sound design

| Part | Engine choice | Guide | Basis |
|---|---|---|---|
| Kick | MACRO KICK | 909 style | S [s112], S [s113]; J |
| Drums | broken and straight kick patterns | swing 55–65 % at 120–125 BPM | S [s113] |
| Bass | FM | clear low-mid, syncopated, dead notes | S [s108]; J |
| Stab | FM chord, short | the harmonic hook | J |
| Lead | MACRO VOWL | a voice-like line, as a stand-in for vocals | J |
| Pad | FM with chord | replaces the one-note pad | R, M |
| Sequence | MONO, resonant | behind the stab, panned left | J |

FM craft: sidebands appear at carrier ± n × modulator. The modulation index sets the brightness.
An envelope on the modulator changes the tone over time (S [s118]).

909 kick method: a shaped saw or triangle with a pitch envelope, noise and a click
(S [s109], S [s112]).

## 3. Arrangement

| Item | Guide | Label |
|---|---|---|
| Tempo | 124–132 BPM | J; no source for Logic |
| Form | intro, drop, breakdown, build, drop | J |
| Variation | change one element every 4 or 8 bars, in 16-bar blocks; include the drum pattern | S [s127], S [s129] (general); J (drum pattern) |
| Harmony | minor or dorian, seventh chords | J |

## 4. Mix

| Order | Part | Target |
|---|---|---|
| 1 | kick | reference |
| 2 | bass | within 9 dB of the kick at 60–120 Hz |
| 3 | stab, lead | the lead at or above the pad |
| 4 | pad | 8 to 12 dB under the kick |

## 5. What our generator does now, and what differs

| Item | Now | Guide | Label |
|---|---|---|---|
| Lead against pad | -8.1 dB | 0 dB or more | M |
| Bass against kick, 60–120 Hz | -4.4 dB | keep | M |
| Pad against kick | -6.2 dB | -8 dB or less | M, J |
| Pad chord | one note | chord | M (other styles), R |
| Stab chord | sounds (FM) | keep | R |
| Bass pattern | 3 of 3 patterns start on the kick | move most notes off the kick | R; S [s104] |
| Pan | all centre | pan plan | R |
| Swing | none | try 55–60 % | R; S [s113] |

On the scratch copy the tested values gave: lead +2.8 dB over pad, pad -11.9 dB under kick,
breakdown -6.4 dB against drop (**M**, n = 3).

[s031]: https://nr.world/dj-hell/
[s034]: https://www.15questions.net/interview/fifteen-questions-interview-jam-el-mar/
[s035]: https://www.bonedo.de/artikel/gear-chat-jam-el-mar-im-interview/
[s040]: https://www.amazona.de/community/der-sound-of-frankfurt-und-die-goldenen-techno-jahre-1989-1993/
[s042]: https://articles.roland.com/listening-guide-essential-early-trance/
[s104]: https://www.musicradar.com/how-to/how-to-program-drums-and-bass-to-work-well-together
[s108]: https://www.attackmagazine.com/technique/passing-notes/5-tips-to-improve-your-synth-basslines/
[s109]: https://www.soundonsound.com/techniques/practical-bass-drum-synthesis
[s112]: https://www.musicradar.com/how-to/how-to-recreate-classic-analogue-drum-sounds-in-your-daw-and-with-hardware
[s113]: https://www.attackmagazine.com/technique/beat-dissected/driven-909/
[s118]: https://www.soundonsound.com/techniques/introduction-frequency-modulation
[s127]: https://www.musicradar.com/tuition/tech/creating-a-club-track-10-mix-and-arrangement-tips-175793
[s129]: https://www.musicradar.com/tuition/tech/26-trance-tips-34006
