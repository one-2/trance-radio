# Eye Q: early 1990s Frankfurt, melodic and layered

Common rules: [mix-and-space.md](mix-and-space.md). Labels: [README.md](README.md).

**Summary.** The sources describe the people, the label and the mood. They give almost no synth
settings, no tempo and no mix detail. Most of the sound design below is my judgement.

## 1. Context and reference records

| Fact | Label |
|---|---|
| Sven Väth, Matthias Hoffmann and Heinz Roth founded Eye Q in Frankfurt. | S [s003]; S [s041] gives the year 1991 |
| Main producers: Ralf Hildenbeutel, Matthias Hoffmann, Stevie B-Zet. | S [s003] |
| Sub-labels: Harthouse (harder) and Recycle or Die (ambient). | S [s003] |
| The label ran from 1991 to 1997. It moved to Berlin in 1997 and closed soon after the move. | S [s040]; S [s004] (closure) |
| Hildenbeutel has a classical piano background. Influences: synth pop, 1980s rock, Kraftwerk, Jarre, Ultravox. | S [s003] |
| Studio days followed club weekends. The sound mixed beats and pads with classical influence and had an emotional effect. | S [s003] |
| Hildenbeutel on 1990s electronic music in general: not the A/B song form, nearer to classical form. | S [s004] |
| Sessions sometimes used flute and violin players, and samples. Earth Nation used guitar. | S [s003] |
| Väth says the early kick had to be quite loud in reduced arrangements. | S [s014] |

Reference records that the pages name:

| Record | Note | Label |
|---|---|---|
| Sven Väth, "Accident in Paradise" (album) | Hildenbeutel co-production | S [s004] |
| "The Harlequin, the Robot and the Ballet-Dancer" (album) | Väth and Hildenbeutel | S [s004] |
| Barbarella project | one side a hard club track, one side a trance track | S [s004] |
| Cygnus X, "Superstring" | Eye Q / Harthouse family | S [s042] |

Gear that Hildenbeutel names for live work: Nord Lead, Roland JD-800, rack modules, MIDI sequencer,
electronic drums (S [s004]). **J:** Nord Lead appeared in the mid-1990s, so this list is later than
the first records.

**Not found:** tempo, key, synth patches, effect settings or mix levels for Eye Q records.

## 2. Sound design

| Part | Engine choice | Settings | Basis |
|---|---|---|---|
| Kick | MACRO KICK | keep; loud and clear in a sparse bar | S [s014]; J |
| Bass | MONO | round, low-mid weight; `SUB = 00`, `CUTOFF = 50` | M: more 60–120 Hz; J |
| Pad | FM with chord | two oscillators 1:1, feedback 6, slow attack, full sustain | R, M: chord sounds |
| Lead | FM | keep; the melody must be in front | J |
| Sequence | ACID, square | arpeggio under the pad, panned left | J |
| Hats | MACRO CYMB | soft, open offbeat, panned right | J |

Pad and string craft from general sources:

| Rule | Label |
|---|---|
| Two saws, one with slight pitch movement, give a PWM-like string. Most string machines relied on a built-in chorus. Good ensemble sounds are possible without it. | S [s119] |
| Saw and pulse fill the space. Sine and triangle give warmth. | S [s121] |
| A convincing acoustic piano needs samples. | S [s120] |
| Synthesis can give convincing strings. | S [s119] |

FM pad that I tested (**M**, chord tones present):

```
[inst pad]
type = FM
mod_ratio = 100
mod_level = 62
mod_rate = 99 99 99 40
mod_env  = 99 99 99 0
car_ratio = 100
car_rate = 50 99 99 35
car_env  = 99 99 99 0
feedback = 6
```

**J.** This patch is a starting point. It is darker than the present Juno pad. Raise `mod_level` for
more top end. Nobody has listened to it.

## 3. Arrangement

| Item | Guide | Label |
|---|---|---|
| Form | intro, build, drop, breakdown, build, drop | J (present form) |
| Character | long development; classical more than verse and chorus | J (long); S [s004] (form, 1990s electronic music in general) |
| Unit length | 16-bar blocks, one change each 4 or 8 bars | S [s127], S [s129] (general) |
| Breakdown | pad and melody, no kick; quieter than the drop | S [s127], S [s132] |
| Harmony | minor modes with a melody line | J |
| Tempo | 130–136 BPM | J; no source |

`docs/PROFILES.md` says Eye Q is softer than Harthouse and has 24–32 bar breakdowns. The opened
pages support only "Harthouse is harder" (S [s003]). They give no breakdown length.

## 4. Mix

| Order | Part | Target |
|---|---|---|
| 1 | kick | loud; reference |
| 2 | bass | within 9 dB of the kick at 60–120 Hz |
| 3 | lead | at or above the pad |
| 4 | pad | 6 to 9 dB under the kick, wide |
| 5 | sequence, hats | behind, one left, one right |

In the breakdown the pad and lead own the space. Keep the breakdown at least 3 dB under the drop.

## 5. What our generator does now, and what differs

| Item | Now | Guide | Label |
|---|---|---|---|
| Pad chord | one note | chord | M |
| Pad against kick | +5.3 dB | about -8 dB | M |
| Lead against pad | -10.8 dB | 0 dB or more | M |
| Bass against kick, 60–120 Hz | -15.9 dB | -9 dB or more | M |
| Bass sub-oscillator | two octaves down (`SUB = 70`), energy near 20 Hz | `SUB = 00` | R, M |
| Breakdown against drop | +2.5 dB (louder) | -3 dB or less | M |
| Reverb in breakdown | adds 5.3 dB | 6 dB or less | M |
| Pan | all centre | pan plan in mix-and-space §4 | R |
| Bass pattern | 2 of 3 patterns put a note on the kick | offbeat | R; S [s104] |

Tested profile values are in [CHANGES.md](CHANGES.md#tested-profile-values). On the scratch copy
they gave: pad -8.2 dB, lead +4.1 dB over pad, bass -6.7 dB, breakdown -5.2 dB (**M**, n = 3).

[s003]: https://threadsradio.com/post/ralf-hildenbeutel-eye-q-earth-nation-and-frankfurts-90s-trance-scene
[s004]: http://classicaltrance.blogspot.com/2008/12/interview-ralf-hildenbeutel-special-4.html
[s014]: https://groove.de/2019/10/11/sven-vaeth-i-suggested-omen-as-a-possible-name-of-the-club-part-2/
[s040]: https://www.amazona.de/community/der-sound-of-frankfurt-und-die-goldenen-techno-jahre-1989-1993/
[s041]: https://edmidentity.com/2023/12/13/germanys-trance-legacy-from-berlin-to-frankfurt/
[s042]: https://articles.roland.com/listening-guide-essential-early-trance/
[s104]: https://www.musicradar.com/how-to/how-to-program-drums-and-bass-to-work-well-together
[s119]: https://www.soundonsound.com/techniques/synthesizing-strings-pwm-string-sounds
[s120]: https://www.soundonsound.com/techniques/synthesizing-pianos
[s121]: https://www.soundonsound.com/techniques/creating-using-synth-pad-sounds
[s127]: https://www.musicradar.com/tuition/tech/creating-a-club-track-10-mix-and-arrangement-tips-175793
[s129]: https://www.musicradar.com/tuition/tech/26-trance-tips-34006
[s132]: https://www.cambridge.org/core/product/A0748DBC5425594BE0F95D9AE0676DDC/core-reader
