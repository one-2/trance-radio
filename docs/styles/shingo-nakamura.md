# Shingo Nakamura: melodic progressive, piano and soft pads

Common rules: [mix-and-space.md](mix-and-space.md). Labels: [README.md](README.md).

**Summary.** The interviews give the tools and the working order. They give few numbers. The piano
is the main instrument, and the generator has no piano sample.

## 1. Context and reference records

| Fact | Label |
|---|---|
| Piano melodies are the main style. | S [s046], S [s050] |
| Influences: BT ("Flaming June"), Anjunadeep, chord progressions from melodic hardcore. | S [s047], S [s050] |
| DJ sets run near 120–124 BPM. The aim is calm, emotional music with a club groove. | S [s047] |
| An automatic analysis of 10 tracks: 118–128 BPM, median 123, 70 % minor. It can be wrong. | S [s052] |

| Reference record | Note | Label |
|---|---|---|
| "Glow" (single, February 2021; album, June 2021) | the single is the first Monstercat Silk release; the album uses an analog synth for warmth; the single "Phenomena" has more percussion | S [s046], S [s051] |
| Glow review | fewer piano melodies than before, long strings, plucks, deep bass, calm; the opening track "Commence" is a 2.5 minute atmospheric piece | S [s048] |
| "Underneath" | production walk-through | S [s043] |
| "Focus" | started at 123 BPM, ended at 118 BPM | S [s049] |

## 2. Sound design and mix tools from the interviews

| Tool or method | Label |
|---|---|
| "Falling Off": a warm, weak-attack piano is the main instrument. | S [s045] |
| NEXUS for pads, bass and piano. | S [s043] |
| Sidechain volume shaping on pads, bass and the percussion loop. | S [s043] |
| Low-pass automation and sidechain on pads for a trance-like air. The pad highs are usually cut. | S [s043] |
| Filters on most sounds. Automated filter, delay and reverb. | S [s043] |
| A clear, rich reverb with low cut on vocals and arpeggios. | S [s043] |
| The same reverb on melodies, pads, claps and hats. A ducked delay. | S [s045] |
| Many EQs. Master EQ, compressor and limiter. OTT on almost all sounds, sometimes on the master. | S [s045] |
| Work order: melody and chords first, then pads, drums, bass. | S [s045], S [s047] |
| "Not empty and not too much": small one-off details, changing fills, velocity. | S [s043] |

| Part | Engine choice | Guide | Basis |
|---|---|---|---|
| Lead (piano role) | FM | soft attack, long decay; harder notes brighter | S [s120]; J |
| Pad | FM with chord | warm, highs cut, gated to the offbeat | S [s043] (highs cut, sidechain); J (warm, offbeat gate); R, M |
| Bass | MONO | deep but audible; `SUB = 00`, `CUTOFF = 48` | M; J |
| Pluck | POLY | short, delayed, behind | J |
| Drums | MACRO | gentle, soft clap, soft hats | J |

**S [s120]:** subtractive or FM synthesis does not give a convincing acoustic piano. FM gives an
electric piano. **J:** call the lead an electric piano, or load a piano sample or SoundFont (engine
supports them; the radio loads none).

## 3. Arrangement

| Item | Guide | Label |
|---|---|---|
| Tempo | 121–124 BPM | J; S [s047] sets near 120–124; S [s052] 10 tracks, 118–128, median 123 |
| Intro | atmospheric, long | J |
| Form | intro, build, drop, breakdown, build, drop | J |
| Harmony | minor mostly, major sometimes; sevenths | S [s052]; J |
| Change | small details and changing fills; each 8 bars | S [s043]; J (8 bars) |

## 4. Mix

The pad is a featured part here. It can be louder than in other styles.

| Order | Part | Target |
|---|---|---|
| 1 | kick | gentle, reference |
| 2 | bass | within 9 dB of the kick at 60–120 Hz |
| 3 | lead (piano) | in front, above the pad |
| 4 | pad | 4 to 8 dB under the kick, ducked or gated |
| 5 | pluck, hats | soft, panned |

## 5. What our generator does now, and what differs

| Item | Now | Guide | Label |
|---|---|---|---|
| Bass against kick, 60–120 Hz | -29.1 dB | -9 dB or more | M |
| Bass energy, 20–60 Hz against 60–120 Hz | +20.2 dB | 0 dB or less | M |
| Pad against kick | +3.9 dB | -4 to -8 dB | M |
| Lead against pad | -1.2 dB | 0 dB or more | M |
| Breakdown against drop | +4.6 dB (louder) | -3 dB or less | M |
| Reverb in breakdown | adds 4.6 dB | 6 dB or less | M |
| Pad highs | open | low-pass | R; S [s043] |
| Pumping | pad gate only | sidechain on pad and bass | R; S [s043] |
| Piano | FM tone | sample or SoundFont | R |
| Pad chord | one note | chord | M (other styles), R |

On the scratch copy the tested values gave: bass -7.3 dB, pad -5.7 dB, lead +5.7 dB over pad,
breakdown -3.1 dB (**M**, n = 3).

[s043]: https://magneticmag.com/2024/05/how-it-was-made-shingo-nakamura-underneath/
[s045]: https://musictech.com/features/interviews/plugins-i-actually-use-shingo-nakamura-falling-off/
[s046]: https://edmidentity.com/2021/04/01/shingo-nakamura-interview-monstercat-silk/
[s047]: https://edmidentity.com/2026/09/25/shingo-nakamura-interview/
[s048]: https://edmidentity.com/2021/06/11/shingo-nakamura-glow-review/
[s049]: https://www.6amgroup.co/shingo-nakamura-talks-collab-with-spotify-and-new-projects/
[s050]: https://www.cultr.com/news/where-it-started-shingo-nakamura/
[s051]: https://www.beatportal.com/articles/541446-prog-house-champ-shingo-nakamura-drops-monstercat-silks-debut-release
[s052]: https://www.mixgraph.io/artists/shingo-nakamura
[s120]: https://www.soundonsound.com/techniques/synthesizing-pianos
