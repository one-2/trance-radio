# Profiles

A profile selects a whole style: tempo, harmony, form, patterns, instruments and send effects.
Each profile is one text file in `profiles/`. The build puts the files into the program.

**The radio has no connection with any artist or label named here.** A name says which style the
profile refers to. No melody, riff, sample or song is copied. The notes come from the generator.

## Use

| Where | How |
|---|---|
| Player | `trance-radio --profile harthouse`. `trance-radio profiles` lists the names |
| Web page | BAND and the six preset keys, or `?profile=harthouse` |
| MCP | `get_profiles`, `set_profile` |

A switch starts at the next 8-bar unit. It starts the new profile's form from its first section.
The old notes end with their old instruments. The reverb, delay and chorus settings change at once.

| Name | BPM (automatic) | In one line |
|---|---|---|
| `radio` (default) | 132-142 | the style before profiles |
| `eye-q` | 130-136 | hypnotic and layered, minor with a major V, a short bell figure |
| `harthouse` | 138-144 | two acid lines, dark minor progressions, long drops, no lead melody |
| `logic` | 124-132 | broken kick patterns, FM stabs, minor with seventh chords, a short saw figure |
| `shingo-nakamura` | 121-124 | a short FM piano figure, soft pumping pad, gentle drums, major and minor |
| `tangerine-dream` | 100-116 | no drums, two interlocked sequences that change, a choir and a flute over a drone |
| `tdj` | 138-145 | major and minor, rolling bass, gated wide pad, fast arpeggio, vowel chops |
| `kraftwerk` | 106-126 | dry machine drums, sparse figures that repeat exactly, a voice-like tune, mostly major |
| `orbital` | 120-132 | one riff that holds while the chords move, breakbeats, bells |
| `superstition` | 134-138 | bubbling off-beat bass, a stuttering echoed figure that waits for the breakdown |
| `oliver-lieb` | 133-139 | tuned percussion, very deep bass, little melody |
| `resistance-d` | 142-148 | rolling bass and dense sequence under a string melody |
| `klaus-schulze` | 76-92 | one long drone, a bass sequence that moves with the chord, gliding solo, late drums |
| `torsten-fenslau` | 121-126 | house kit, syncopated octave bass, short FM stab hook |
| `jam-and-spoon` | 128-134 | growling resonant line, tom line, plucked guitar hook in long breakdowns |
| `james-holden` | 100-116 | odd loop lengths against each other, distortion, drone, one long build |
| `john-tejada` | 121-126 | crisp syncopated drums, mono bass riff, long lead phrase, dry |
| `capricorn` | 128-132 | marching snare rolls, marimba-like bells, off-beat bass |

The head unit has 17 stations in three banks of six (the third has five). BAND shows the next bank on
the preset keys; previous and next walk all stations. Bank 1: `eye-q` to `tdj`. Banks 2 and 3: the
others, in the table's order. Each station from `kraftwerk` on has a style guide in `docs/styles/`, and
so has `tangerine-dream`.
Each guide says what its sources are worth: page read, search summary or judgement.

## Links to the originals

Each station links to a label compilation or to one album, set or track. S = page read. SS = search
summary only. "Best" means that the source calls it best. Nobody opened the links to test them.

| Station | Link | Source | What the source says | Read |
|---|---|---|---|---|
| `eye-q` | [Behind the Eye Vol.1](https://www.discogs.com/master/44374-Various-Behind-The-Eye-Eye-Q-Compilation-Vol-1) | same page | one user: "seminal" | SS |
| `harthouse` | [The Point of No Return, Chapter 1](https://www.discogs.com/master/35463-Various-Harthouse-The-Point-Of-No-Return-Chapter-1) | same page | one user: "the first and the finest"; another rates Chapter 3 best | SS |
| `logic` | [Logic Trance](https://www.discogs.com/master/36946-Various-Logic-Trance) | same page | no "best" claim found | SS |
| `shingo-nakamura` | [Glow](https://music.apple.com/us/album/glow/1561661674) | <https://edmidentity.com/2021/06/11/shingo-nakamura-glow-review/> | "progressive masterclass"; no "best" | S |
| `tangerine-dream` | [Phaedra](https://music.apple.com/us/album/phaedra/723871803) | <https://www.treblezine.com/best-tangerine-dream-albums-beginners-guide/> | best: "the undisputed top of the mountain" | S |
| `tdj` | [TDJ123](https://tdjmusic.bandcamp.com/album/tdj123) | <https://www.ledevoir.com/culture/musique/726150/electronique-tdj123-tdj> | praises it; no "best" | SS |
| `kraftwerk` | [Trans-Europe Express](https://music.apple.com/us/album/726144557) | <https://www.nme.com/blogs/nme-blogs/kraftwerk-rank-the-albums-763903> | first of 11 albums | S |
| `orbital` | [In Sides](https://orbitalofficial.bandcamp.com/album/in-sides) | <https://www.besteveralbums.com/thechart.php?b=2654> | first of the Orbital albums | S |
| `superstition` | [Nostalgia Vol.2](https://superstitionrecords.bandcamp.com/album/superstition-nostalgia-vol-2) | the linked page | the label: "groundbreaking"; no "best". The owner named this series | S |
| `oliver-lieb` | [L.S.G., Rendezvous in Outer Space](https://oliverlieb.bandcamp.com/album/rendezvous-in-outer-space-lp-remastered) | <https://emcritic.blogspot.com/2009/12/lsg-rendezvous-in-outer-space-original.html> | "most comprehensive"; no "best" | SS |
| `resistance-d` | [Ztringz of Life](https://resistanced.bandcamp.com/album/ztringz-of-life) | <https://www.stadtkindfrankfurt.de/pascal-f-e-o-s-1968-2020/> | "das herausragende Album" (the outstanding album) | S |
| `klaus-schulze` | [Timewind](https://music.apple.com/us/album/timewind/714562581) | <https://www.synthtopia.com/content/2014/12/31/five-essential-klaus-schulze-albums/> | on "just about any best of list"; another critic puts Irrlicht first | S |
| `torsten-fenslau` | [The Dream: Best Of](https://www.discogs.com/release/49333-Torsten-Fenslau-The-Dream-Best-Of-Torsten-Fenslau) | same page | 4.73 of 5, n=103, spread not shown; no "best" | SS |
| `jam-and-spoon` | [Tripomatic Fairytales 2001](https://music.apple.com/us/album/tripomatic-fairytales-2001-deluxe-edition/767059929) | <https://tranceattack.net/jam-spoons-tripomatic-fairytales> | Mixmag: 21st most influential dance album; no "best" | S (URL: SS) |
| `james-holden` | [The Inheritors](https://jamesholden.bandcamp.com/album/the-inheritors) | <https://ra.co/reviews/13153> | praises it; does not rank his records | S |
| `john-tejada` | [Parabolas](https://johntejada.bandcamp.com/album/parabolas) | the linked page | the label: "a true highlight"; no "best" | S |
| `capricorn` | [20 Hz (a single)](https://randsrecords.bandcamp.com/track/20hz) | <https://sensationrecords.com/capricorn-20hz/> | "all-time anthem" (shop text) | S |

## The sound of all styles but `tdj`

The owner's demo style: hypnotic, minimal, repetitive, but progressive. No chiptune sounds.

| Rule | In the data |
|---|---|
| The chords stay on the tonic for most of a line | `chords` |
| The lead is a figure of 1 or 2 bars, not a melody | `style = loop` |
| Figures change by 1 or 2 notes in 8 bars | `evolve = on`, `mutate = 1` |
| A section grows by its filter and by parts that enter | `lpf`, `@N` |
| Drums are CC0 samples (`sounds/`), not synthesised. `kraftwerk` and `john-tejada` synthesise some, for a drum-machine sound | `type = SAMPLE` |
| No square or pulse voice for a lead or a sequence | `[inst lead]`, `[inst seq]` |
| Each part has its place: EQ, pan, filtered reverb and delay, bass between the kicks | `low_cut`, `pan`, `*_cut` |

`tdj` keeps the sound that the owner approved: synthesised `MACRO` drums, arpeggio, one-note pad
(`chord = off`; `on` plays the chord).
The mix pass ([MIXING.md](MIXING.md)) changed its levels, the bass sub-oscillator and EQ, and added a limiter gain.

## What the sources are worth

This section and the sections on `radio`, the three Frankfurt labels, `shingo-nakamura` and `tdj`
describe the music only; their links are under "Links to the originals". For their music I did not open any page. Page fetches were not permitted or not possible. **Every statement marked
"source" below comes from a search-result summary.** I did not check it against the page. Several
sources are wikis, user databases and marketing text. No source gave a measured tempo, key or section
length for any of the three labels, or for TDJ. All patterns and patches are my judgement. Nobody has
compared the output with records by ear.

## radio

The style before this change, now written as data: intro, build, drop, breakdown, build, drop;
132-142 BPM; minor keys; sampled drums, SH-101-style bass, 303-style line, pad, short lead figure, hoover stab.
The same seed does not give the same notes as the version before profiles.

## The three Frankfurt labels

| | `eye-q` | `harthouse` | `logic` |
|---|---|---|---|
| BPM | 130-136 | 138-144 | 124-132 |
| Harmony | minor, add9; V and bII | minor, triads; bII | minor, sevenths; IV, V and bvii |
| Breakdown key, semitones up | 3 or 5 | 1 or 6 | 10 or 5 |
| Kick | soft, four on the floor | hard, four on the floor | three patterns, two of them broken |
| Main voice | a short FM bell figure | two acid lines | stabs and a short saw figure |
| Breakdown | 24-32 bars | 8-16 bars | 8-16 bars, drums go on lightly |

From sources: Eye Q took a softer approach than Harthouse, which was harder and more minimal.
My judgement: nearly all of the numbers in this table, and most of what sets `logic` apart.

### Harmony of the three

All three are in natural minor. Each cycle picks one line of four chords, 2 bars per chord. The
breakdown of each cycle moves to another key. The build after it is back in the cycle's key. A key
that you set (`set key`) stays in the breakdown too.

Chords in A minor. **Bold** chords have a note outside A minor.

| Profile | Progressions (2 bars a chord) | Breakdown |
|---|---|---|
| `eye-q` | Am Am F F; Am Am Am **E**; Am Am **Bb** Am; Am Am F **E**; Am F Am **E**; Am Am Dm **E**; Am only | C or D minor |
| `harthouse` | Am only; Am Am Am **Bb**; Am Am G Am; Am Am Am **E**; Am Am **Bb** Am; Am **Bb** Am **E** | A# or D# minor |
| `logic` | Am Am F F; Am Am Am G; Am Am **D D**; Am Am Am **E**; Am Am F **E**; Am **Gm** Am **E** | G or D minor |

While a chord sounds, bass, pad, stab, lead and sequences use one scale: the key's minor scale with
the chord's three notes written over it. Under E major the G is G# in every part. The tests check
each note that starts against this rule. A passing note can be a semitone from a chord note (F over
E major).

These progressions are my judgement, made after the owner's listening note: more minor key, more
movement outside the key, more standard progressions. No source gives chords for these labels.

### eye-q

| Statement | Basis |
|---|---|
| Trance label in the Frankfurt area (Offenbach), from about 1990-1992; stopped in 1997. Harthouse was its sublabel | source |
| Softer approach than Harthouse; melodic, layered, hypnotic, with classical ambitions | source |
| Producers included Ralf Hildenbeutel, Stevie B-Zet, A.C. Boutsen, Oliver Lieb | source (not used in the data) |
| Tempo, the progressions, add9 pads with chorus, long breakdowns, a repeating bell figure, hall reverb, ping-pong delay | judgement |

Sources (search summaries):
- "Eye Q (record label)", <https://en.wikipedia.org/wiki/Eye_Q_(record_label)>
- "German techno", <https://en.wikipedia.org/wiki/German_techno>
- "Progressive House and the Birth of Trance", <https://gear-book.app/guides/progressive-house-and-the-birth-of-trance>

### harthouse

| Statement | Basis |
|---|---|
| Sublabel of Eye Q from 1992, with a harder, more minimal sound | source |
| Hardfloor's "Acperience" was an early success: TB-303 lines, 909 drums, a slow build, a snare roll | source |
| Acid trance typically runs at 135-145 BPM (a genre figure, not a label figure) | source |
| The progressions, two acid lines, no lead, drops of 32-48 bars, distorted drums, small dry room | judgement |

Sources (search summaries):
- "History of Harthouse", <https://ucm.one/en/music-labels/harthouse/history-of-harthouse>
- "Hardfloor", <https://en.wikipedia.org/wiki/Hardfloor>
- "TB Resuscitation", <https://rateyourmusic.com/release/album/hardfloor/tb-resuscitation/>
- "Acid Trance: history, key tracks and production guide", <https://sonaa.ca/en/styles/trance/acid-trance/>

### logic

The sources for this label's sound are thin. They say who ran it and what its compilations held.
They do not describe a label sound.

| Statement | Basis |
|---|---|
| Founded in 1989 in the Frankfurt area by Michael Münzing and Luca Anzilotti | source (one) |
| DJ Hell was A&R manager from 1992 and compiled "Logic Trance" | source |
| The "Logic Trance" compilations are tagged trance, ambient, hard trance, progressive, house, breakbeat | source (user database) |
| Jam & Spoon released on Logic | source |
| Therefore: a crossover style with broken kicks, house-like stabs, an ambient intro, a lower tempo | judgement |

Sources (search summaries):
- "Label Logic", <https://www.roughtrade.com/de-de/label/label-logic>
- "DJ Hell", <https://en.wikipedia.org/wiki/DJ_Hell>
- "Jam & Spoon", <https://en.wikipedia.org/wiki/Jam_%26_Spoon>
- "Logic Trance", <https://www.discogs.com/release/934600-Various-Logic-Trance>
- "Logic Trance 2", <https://www.discogs.com/release/214694-Various-Logic-Trance-2>

## shingo-nakamura

| Statement | Basis |
|---|---|
| Progressive house that joins deep, lyrical sounds with classical piano | source |
| One track ("Feeling", with Warung) is 122 BPM, G minor | source |
| A third-party profile gives 122-128 BPM, median 123, mostly minor, for 7 tracks | source (small sample) |
| Pads and bass are ducked by a side-chain; lush pads over sub bass in breaks | source |
| Chord progressions, FM piano, drum patterns, the pumping pad gate (the engine has no side-chain), section lengths | judgement |

Sources (search summaries):
- "Shingo Nakamura", <https://www.beatport.com/artist/shingo-nakamura/85591>
- "Feeling", <https://www.beatport.com/track/feeling/21063153>
- "Shingo Nakamura", <https://www.mixgraph.io/artists/shingo-nakamura>
- "How it was made: Underneath", <https://magneticmag.com/2024/05/how-it-was-made-shingo-nakamura-underneath/>
- "Shingo Nakamura interview", <https://edmidentity.com/2021/04/01/shingo-nakamura-interview-monstercat-silk/>

## tangerine-dream

The former `berlin-school` profile. See [styles/tangerine-dream.md](styles/tangerine-dream.md).

## tdj

| Statement | Basis |
|---|---|
| Geneviève Ryan-Martel, Montreal; releases as TDJ from 2020 | source |
| Trance with Eurodance influence; described by the artist as euphoric and uplifting | source |
| Named influences include early Tiësto, Push and ATB | source |
| The debut album is described as having slower tempos | source |
| 138-145 BPM, major and minor, the patterns, gated wide pad, vowel chops, hoover stab, short sections | judgement |

No source gave a tempo. The tempo range may be higher than the newest records.

Sources (search summaries):
- "TDJ: Geneviève Ryan-Martel, Re-invented", <https://www.socanmagazine.ca/features/tdj-genevieve-ryan-martel-re-invented/>
- "TDJ, la productrice et DJ montréalaise qui remet la trance et l'eurodance à la mode", <https://numero.com/culture/musique/tdj-la-productrice-et-dj-montrealaise-qui-remet-la-trance-et-leurodance-a-la-mode/>
- "TDJ announces debut album", <https://djmag.com/news/tdj-announces-debut-album-shares-where-my-angel-listen>
- "In conversation with TDJ", <https://www.numeronetherlands.com/in-conversation-with/in-conversation-with-tdj>

## Levels

[MIXING.md](MIXING.md) gives the targets and the method for the mix of a station.

## The file format

`key = value` lines in blocks. `#` starts a comment. A wrong key or value stops the build's tests
with the line number. **Levels, sends, filter values and engine parameters are hex (00-FF).**
Counts, percent, BPM and MIDI notes are decimal.

Top, before the first block:

| Key | Meaning |
|---|---|
| `name`, `title` | the name for `--profile`; one line of text |
| `link`, `link_text` | optional: the originals' page and the text of the link to it |
| `bpm = lo hi` | the range of the automatic tempo |
| `bpm_set = lo hi` | the range a `set bpm` command allows |
| `bpm_drift` | largest tempo change from one cycle to the next |
| `modes = minor:60 major:40` | weights of `minor`, `harmonic-minor`, `phrygian`, `dorian`, `major` |
| `key_moves` | semitones a new cycle may move the key |
| `chords = 0 5 2 6` | four scale degrees (0 = the tonic), one per 2 bars; several lines = alternatives. Or `chords = walk 5 3 6 2 4` |
| `harmony = chord` | every pitched part uses the current chord's scale. Allows `4M` (major), `6m` (minor) and `b1M` (root a semitone down). Needs lines of chords, not a walk. Default `key` |
| `form` | the sections of one cycle: `intro`, `build`, `drop`, `breakdown` |
| `limiter` | input gain of the master limiter, hex: `00` = x1 (default), `FF` = x4 |
| `break_fill = hats` | a breakdown's fill is hats, not noise (default `noise`) |
| `fill = seq` | fills are sequence notes. Else drums and noise. In a unit with a snare roll, the drum fill is in bar 4 |

`[section NAME]`:

| Key | Meaning |
|---|---|
| `units = lo hi` | length in units of 8 bars |
| `play` | parts: `kick clap hats bass seq pad lead stab seq2`. `@N` from unit N, `@last` last unit only, `@half` from bar 5 of the first unit, `@cut` silent at the end, `@eN` only when energy is N or more |
| `lpf = from to` | sequence low-pass from the first to the last bar of the section |
| `key_shift = 3 5` | semitones above the cycle's key, for this section only. One value per cycle. Not used when a key is set |
| `roll`, `riser`, `crash`, `open_hats`, `lead_thin`, `pad_hold` | `on` or `off` |
| `pad_vol`, `lead_vol`, `reverb_wet`, `delay_wet` | levels |

`[part NAME]`:

| Key | Parts | Meaning |
|---|---|---|
| `pattern` | kick, clap, hats, bass, pad, stab | 16 characters, one per 16th: `.` nothing, `x` hit, `X` accent, `o` soft hit (hats: open; bass: octave up), `5` fifth, `b` seventh, `-` off. Several lines = alternatives, one per cycle |
| `low`, `vol`, `delay` | pitched parts | lowest MIDI note, level, delay send |
| `jump` | bass | percent of beats whose last 16th jumps an octave |
| `ghost` | hats | percent of free steps with a quiet hit at energy 100 |
| `lengths`, `rates` | seq, seq2 | choices of length in steps and of 16ths per step |
| `degrees`, `density`, `accent`, `mutate`, `gate` | seq, seq2 | note choices, percent of notes, percent of accents, notes changed per unit, note length in 16ths |
| `evolve = on` | seq, seq2 | changes stay and add up until the next cycle |
| `follow = key` | seq, seq2, pad | stay on the key (a drone), not on the chord |
| `style = walk`, `arp` or `loop` | lead | random melody, a chord arpeggio with `shape`, or a short repeating figure. `loop` takes `lengths`, `rates`, `degrees`, `density`, `accent`, `mutate` (notes per unit, no more), `evolve`, `gate`, `follow` |
| `strong`, `weak`, `grid` | lead | percent of notes on beats and between them; 16ths between notes |
| `every` | stab | every Nth bar |
| `chord` | stab, pad | play the chord (CHD). Default: stab `off`, pad `on` |
| `kind` | pad | `triad`, `seventh`, `add9`, `sus2` |

`[inst NAME]` for all of `kick clap hat openhat bass seq pad lead riser stab crash`: `type` (`ACID`,
`MONO`, `POLY`, `HOOVER`, `MACRO`, `FM`, `SAMPLE`), `volume`, `reverb`, `delay`, `chorus`, `pan`.
`MACRO` takes `model`, `timbre`, `color`, `hold`, `decay`. `FM` has two operators: `mod_` and `car_`
with `ratio` (hundredths), `level` (0-99), `rate` and `env` (four values, 0-99), and `feedback`. The
others take the engine's parameter names, for example `CUTOFF`.

`SAMPLE` plays a drum (kick, clap, hat, openhat, riser, crash only): `sample = Kicks/bd_haus.flac`, a
file of `sounds/Samples/Factory/` that `CMakeLists.txt` lists; `tune` in semitones; `hold` and `decay`
cut it short.

EQ, in decimal Hz, for any instrument: `low_cut = 150`, `high_cut = 8000`, `bell = 3500 -5` (Hz, dB).

`[vary]`: `seq.CUTOFF = 38 70` picks a new value in that range for each cycle (8 entries at most).

`[effects]`: `reverb_algo` (0 default, 1 hall, 2 room, 3 plate, 4 foil), `reverb_size`,
`reverb_decay = lo hi`, `reverb_damp`, `delay_time` (note value: 3 = 1/8, 10 = dotted 1/8),
`delay_feedback = lo hi`, `delay_tone`, `delay_pong`, `delay_reverb`, `chorus_mode` (0-2),
`chorus_wet`. In decimal: `reverb_low_cut`, `reverb_high_cut`, `delay_low_cut`, `delay_high_cut`
(Hz, on what goes in) and `reverb_pre` (pre-delay in ms, 0-150).

To add a profile: add the file, add its name to `PROFILES` in `CMakeLists.txt` and to the matrix in
`.github/workflows/ci.yml`, and change the count of 18 in the tests. A station also needs its title in
`src/core/beat.h`.

`link` (an `https://` address of the artist's or label's originals) and `link_text` go together. The web
page and the app show them under the unit. Use only a URL that a search result or a page showed.
`radio` has none.
