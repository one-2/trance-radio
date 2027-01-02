# Citation check of the style guides

226 of 227 S claims are checked against the page texts. 182 hold, 42 hold in part, 2 are not on
the page. For 1 claim the page is not available. All 45 claims that did not fully hold are corrected.

## Counts

Base: commit `9d9dac4`, before the corrections. N = 227 S claims. K = 226 checked.

| File | N | holds | holds in part | not on the page | page not available |
|---|---|---|---|---|---|
| mix-and-space | 65 | 54 | 10 | 0 | 1 |
| eye-q | 23 | 16 | 7 | 0 | 0 |
| harthouse | 23 | 20 | 3 | 0 | 0 |
| logic | 17 | 15 | 2 | 0 | 0 |
| shingo-nakamura | 28 | 19 | 7 | 2 | 0 |
| berlin-school | 30 | 25 | 5 | 0 | 0 |
| tdj | 19 | 14 | 5 | 0 | 0 |
| CHANGES | 22 | 19 | 3 | 0 | 0 |
| **Total** | **227** | **182** | **42** | **2** | **1** |

One table row or one prose statement with the label S is one claim. A claim with several sources
counts once. A claim that appears in two places counts twice. A claim with S and J holds when the
page supports the S part and the label separates the two parts.

## Not checked

| Item | Reason |
|---|---|
| mix-and-space §8, "A build raises energy, stops for one beat to one bar, then drops" | [s130] is its only source. The text of [s130] is not in this clone. One download attempt failed (proxy error 403). |
| [s130] as a second source in 3 more claims: harthouse "Build", tdj "Build", tdj "Before the drop" | Same reason. The verdict uses the other sources. These 3 claims are in K. So 223 claims are checked against all their sources. |

## Method

- One reader, one pass. No second person checked the verdicts.
- The search text had normal hyphens, quotes and spaces. The verdict comes from the passage, not from
  a search hit.
- Short pages were read in full. In long pages the reader read the passages around the topic, not
  every line. So "not on the page" can miss a sentence in a long page. Both such verdicts
  are about [s048], a page of 1826 words.
- The check compares the guide with the page. It does not test if the page is right.

## Claims that did not fully hold

### mix-and-space.md

| Claim | What the page says | Change |
|---|---|---|
| §1 Use fewer, larger sounds | [s134]: a big track needs contrast; do not make every sound big; do not add parts | text corrected |
| §2 200–500 Hz is the crowded range | [s083]: a clash at 500 Hz as an example. [s126]: too much low midrange, with a cut at 140 Hz | range is J |
| §2 2–5 kHz is lead presence | [s121]: only the pad dip of 4–6 dB at 3–4 kHz | owner is J |
| §2 Above 8 kHz: hats, low-pass the rest | [s083]: low-pass parts that need no brightness; no frequency | 8 kHz and owner are J |
| §3 Ducking: gate the bass from the kick | [s103]: the kick **opens** the bass gate. This is the opposite of ducking | moved out of the ducking table and explained |
| §5 Further: longer tail | [s082]: more tail relative to the early reflections. [s094] uses a longer pre-delay for distance, not a shorter one | text corrected, disagreement added |
| §5 Lead: pre-delay 50–100 ms | [s095], [s093], [s126]: the numbers are for a lead vocal | "lead vocal"; J for a synth lead |
| §6 Use few sends: one reverb, one delay | [s085]: reports one dance remix; gives no rule | rule is J, page is the example |
| §6 Big pad reverbs are usual in trance | [s134]: yes, for pads and vocals. [s129]: about the detuned-saw synth sound, not pads | split into two rows |
| §7 Single tracks peak at -12 to -18 dBFS | [s087]: only the sound with the highest peaks; the others are relative to it | text corrected |
| §8 A build stops for one beat to one bar | page not available | J, citation removed |

### eye-q.md

| Claim | What the page says | Change |
|---|---|---|
| The label ran from 1991 to 1996 or 1997 | [s040]: 1991–1997, move to Berlin in 1997. [s004]: it went down soon after the move. The "1996, 1997" in [s003] is about Hildenbeutel's own work | dates corrected, [s003] removed |
| The aim was an emotional mix | [s003]: describes the sound and its effect, not an aim | text corrected |
| Arrangements are not the A/B song form | [s004]: about 1990s electronic music in general | scope added |
| A chorus is essential for string machines | [s119]: most relied on it; the page also makes good ensemble sounds without it | text corrected |
| A convincing piano or strings need samples | [s120]: piano only. [s119] shows convincing synthesised strings | strings removed, [s119] row added |
| Long development, classical more than verse and chorus | [s004]: only the form, and in general | "long" is J, scope added |
| One change each 8 bars | [s127]: every 4 or 8 bars. [s129]: 16-bar blocks | "4 or 8 bars" |

### harthouse.md

| Claim | What the page says | Change |
|---|---|---|
| Flügel: favourite gear includes the ASR-10 | [s024]: favourites are the MKS-80 and MS-20. The ASR-10 was the studio centre for about 15 years and is no longer in use | text corrected |
| Flügel: set the low end first | [s026]: attention to the low end; no order | "first" removed |
| "Acperience": economical, exact TB-303 use | [s016]: concise use. [s042]: explores the range of the 303. [s028]: only an example of an acid line | text corrected, sources split |

### logic.md

| Claim | What the page says | Change |
|---|---|---|
| Jam El Mar's gear, "also [s034]" | [s035]: all four items. [s034]: only the Xpander | scope of [s034] added |
| Change the drum pattern and add one layer every 8 bars | [s127]: one change every 4 or 8 bars. [s129]: 16-bar blocks. No drum-pattern rule | text corrected, drum pattern is J |

### shingo-nakamura.md

| Claim | What the page says | Change |
|---|---|---|
| "Glow" is an album and the first Monstercat Silk release, with more percussion | [s051]: the **single** is the first release (February 2021). [s046]: the album comes in June; the percussion remark is about the single "Phenomena" | text corrected |
| Glow review: piano melodies; a 2.5 minute intro | [s048]: fewer piano melodies than before; the 2.5 minute piece is the opening track "Commence" | text corrected |
| A warm, weak-attack piano is the main instrument | [s045]: about one track, "Falling Off" | scope added |
| A light, "airy" reverb | [s043]: clear and rich | text corrected |
| Pad: warm, highs cut, gated to the offbeat | [s043]: highs usually cut; a sidechain | "warm" and "offbeat gate" are J |
| Drums: gentle, soft clap, soft hats | [s048]: **not on the page** | J, citation removed |
| Tempo 121–124 BPM | [s047]: sets near 120–124. [s052]: 118–128, median 123, n = 10 tracks | range is J, page values added |
| Intro: atmospheric, long | [s048]: **not on the page** as a track intro | J, citation removed |
| Small details and fills each 8 bars | [s043]: details and changing fills; no bar count | "8 bars" is J |

### berlin-school.md

| Claim | What the page says | Change |
|---|---|---|
| Schulze brings the bass drum in last | [s059]: sometimes | "sometimes" added |
| Main sequence: 24 dB low-pass, short decay | [s069]: 904A low-pass, decay at 50, no sustain; no slope, no "short" | slope and "short" are J |
| Strings: detune and delay | [s059]: detune and delay. [s119]: detune and chorus | sources split |
| Harmony: a change is an event | [s054]: one key, few changes | "event" is J |
| Form: slow build, long middle, slow close, no drop | [s058], [s059]: only the slow build from drones | the rest is J |

### tdj.md

| Claim | What the page says | Change |
|---|---|---|
| Loves classic trance plucks, for example "Adagio for Strings" | [s072]: two separate facts. "Adagio" started the interest in trance and Eurodance | text corrected |
| Influences: 10 genres | [s074]: PC Music is an influence; 5 genres are styles on the album. [s075]: 4 genres are on a compilation | split into two rows |
| Bass: rolling 16ths between kicks | [s106]: rolling, two layers, cut near 150 Hz; no 16ths between kicks | "16ths between kicks" is J |
| Breakdown: piano or lead states the melody | [s129]: strings, effects, perhaps a vocal; the piano tip is for the main riff | text corrected, melody is J |
| Build: snare roll from quarters to 16ths | [s128]: 8ths, 16ths, 32nds. [s115]: constant 16ths, rising velocity | text corrected, unchecked [s130] removed |

### CHANGES.md

| Claim | What the page says | Change |
|---|---|---|
| §8 Reverb input high cut 6 kHz | [s094]: 10, 5 and 3 kHz by depth; 6.6 kHz on the reverb bus | 6 kHz is J, page values added |
| §10 Depth 6 dB or more for pumping styles | [s043], [s080]: a sidechain; no depth | sources limited to the sidechain |
| §12 Kick note inside 40–65 Hz | [s105], [s114]: tune the kick to the key; no such range | range is J |

## Other corrections

| Place | Fault | Change |
|---|---|---|
| mix-and-space §6, amount of reverb | source statements without a label | S added |
| tdj §2, pads | no label; [s129] is about the synth sound, not pads, so the pages do not disagree | S added, "disagree" removed |
| tdj summary, vocals and guitar are central | no label; [s076], [s077] describe them but do not say "central" | S for the description, J for "central" |
| tdj §1, project started in 2020 | [s074] says 2020; [s076] says 2019 | conflict added (the claim holds) |
| berlin-school §4, sequence is the main voice | [s055], [s059] do not say it | plain J |
| logic §1, heading of the records table | the pages connect Snap! with Logic; [s042] gives R&S for "Stella" | heading and note corrected |
| README, [s124] | a notice that the page is no longer available, not an index | text corrected |

## Statements in PROFILES.md that README calls unsupported

README is right in all 3 cases. `docs/PROFILES.md` is not changed.

| Statement | What the pages say |
|---|---|
| Eye Q is softer than Harthouse | [s003]: Harthouse released the harder music. [s016]: Harthouse is a harder form of trance. No page calls Eye Q soft |
| Breakdown lengths for Eye Q, Harthouse, Logic | No bar count in the label pages. [s132] says only that trance is known for long breakdowns without drums |
| Logic Records founded 1989 | [s040]: 1986 or 1988 |

## Seen, not changed

Two cross-references in mix-and-space.md give the wrong item of CHANGES.md. §3 says item 12 for the
sidechain; it is item 10. §7 says item 13 for the limiter; it is item 11.

[s003]: https://threadsradio.com/post/ralf-hildenbeutel-eye-q-earth-nation-and-frankfurts-90s-trance-scene
[s004]: http://classicaltrance.blogspot.com/2008/12/interview-ralf-hildenbeutel-special-4.html
[s016]: https://ucm.one/en/music-labels/harthouse/
[s024]: https://dynaudio.com/magazine/2016/november/studio-master-roman-fluegel
[s026]: https://www.musicradar.com/news/roman-flgel-on-his-production-philosophy-and-why-he-still-wants-a-moog
[s028]: https://articles.roland.com/beyond-acid-pushing-the-tb-303-into-new-sonic-territory/
[s034]: https://www.15questions.net/interview/fifteen-questions-interview-jam-el-mar/
[s035]: https://www.bonedo.de/artikel/gear-chat-jam-el-mar-im-interview/
[s040]: https://www.amazona.de/community/der-sound-of-frankfurt-und-die-goldenen-techno-jahre-1989-1993/
[s042]: https://articles.roland.com/listening-guide-essential-early-trance/
[s043]: https://magneticmag.com/2024/05/how-it-was-made-shingo-nakamura-underneath/
[s045]: https://musictech.com/features/interviews/plugins-i-actually-use-shingo-nakamura-falling-off/
[s046]: https://edmidentity.com/2021/04/01/shingo-nakamura-interview-monstercat-silk/
[s047]: https://edmidentity.com/2026/09/25/shingo-nakamura-interview/
[s048]: https://edmidentity.com/2021/06/11/shingo-nakamura-glow-review/
[s051]: https://www.beatportal.com/articles/541446-prog-house-champ-shingo-nakamura-drops-monstercat-silks-debut-release
[s052]: https://www.mixgraph.io/artists/shingo-nakamura
[s054]: https://www.soundonsound.com/people/tangerine-dream-changing-use-technology-part-2-1977-1994
[s055]: https://www.soundonsound.com/people/chris-franke-sequencer-king
[s058]: https://www.muzines.co.uk/articles/klaus-schulze/2482
[s059]: https://www.muzines.co.uk/articles/klaus-schulze-on-composing/5918
[s069]: https://www.musicradar.com/tuition/tech/how-to-create-a-berlin-school-sequence-using-moog-model-15-for-ipad-642640
[s072]: https://djmag.com/features/get-know-tdj
[s074]: https://www.beatportal.com/articles/987892-tdjs-trance-odyssey-a-wink-to-the-past-a-door-to-the-future
[s075]: https://www.numeronetherlands.com/in-conversation-with/in-conversation-with-tdj
[s076]: https://numero.com/culture/musique/tdj-la-productrice-et-dj-montrealaise-qui-remet-la-trance-et-leurodance-a-la-mode/
[s077]: https://maze.fr/2022/07/rencontre-avec-tdj-avec-ce-personnage-cest-mon-insecurite-qui-parle-%EF%BF%BC/
[s080]: https://www.avid.com/resource-center/how-to-make-trance-plucks
[s082]: https://www.soundonsound.com/techniques/how-achieve-better-separation-your-mixes
[s083]: https://www.soundonsound.com/techniques/making-space-your-mix
[s085]: https://www.soundonsound.com/techniques/mix-rescue-dance-track
[s087]: https://www.soundonsound.com/techniques/gain-staging-your-daw-software
[s093]: https://www.soundonsound.com/techniques/creating-sense-depth-your-mix
[s094]: https://www.soundonsound.com/techniques/how-create-depth-field-your-mixes
[s095]: https://www.soundonsound.com/techniques/3d-mixing-giving-your-mixes-more-space
[s103]: https://www.soundonsound.com/techniques/low-down-0
[s105]: https://www.musicradar.com/tuition/tech/how-to-tune-your-kick-and-bass-to-stop-them-from-clashing-639140
[s106]: https://www.musicradar.com/tuition/tech/how-to-make-a-trance-bass-sound-263010
[s114]: https://www.attackmagazine.com/technique/tutorials/how-to-tune-kick-snare-tom-drum-samples/
[s115]: https://www.musicradar.com/how-to/how-to-create-the-ultimate-snare-roll-build-up
[s119]: https://www.soundonsound.com/techniques/synthesizing-strings-pwm-string-sounds
[s120]: https://www.soundonsound.com/techniques/synthesizing-pianos
[s121]: https://www.soundonsound.com/techniques/creating-using-synth-pad-sounds
[s124]: https://www.nada.kth.se/utbildning/grukth/exjobb/rapportlistor/2010/rapporter10/szabo_adam_10131.pdf
[s126]: https://www.soundonsound.com/techniques/mix-rescue-strong-arrangements
[s127]: https://www.musicradar.com/tuition/tech/creating-a-club-track-10-mix-and-arrangement-tips-175793
[s128]: https://www.musicradar.com/how-to/build-up-break-down
[s129]: https://www.musicradar.com/tuition/tech/26-trance-tips-34006
[s130]: https://mtosmt.org/issues/mto.21.27.2/mto.21.27.2.smith.pdf
[s132]: https://www.cambridge.org/core/product/A0748DBC5425594BE0F95D9AE0676DDC/core-reader
[s134]: https://www.soundonsound.com/techniques/increasing-loudness-dance-music-production
