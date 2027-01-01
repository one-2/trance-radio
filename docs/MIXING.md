# Mixing a station

A station is done when `tools/mix_measure.py` shows no `FAIL`. Nobody has listened to the result.

## Measure

```
cmake --build build --target mix-render -j2
export TMPDIR=$PWD/out/tmp OMP_NUM_THREADS=1      # a render of 8 minutes is 190 MB; /tmp can be too small
python3 tools/loudness.py                          # tests the meter on known signals
python3 tools/mix_measure.py --json out/X.json STATION
python3 tools/mix_clip.py build/trance-radio build/mix-render STATION out/STATION.wav
```

Needs Python 3 with numpy and scipy. Measure one station at a time. The largest sum of resident
memory that I sampled with the default 4 jobs is 3.1 GB. One station takes about 5 minutes.

| Item | Value |
|---|---|
| Seeds | 1, 2, 3 (n=3). Each value is the median with [min max] |
| Whole mix | 480 s from the start, and 150 s from 1500 s |
| Part alone | 300 s from the start (480 s for a station without drums) |
| Audio | engine float output at 48000 Hz, before the player's clamp and 16 bits |
| Loudness | ITU-R BS.1770-4, integrated, gated (`tools/loudness.py`) |
| True peak | 4 times oversampling |
| Limiter work | peak per 10 ms of a render far under the limiter, scaled up, against the real output |
| Clicks | steps at a 256-frame block edge with smooth audio on both sides |

## Targets

Limits marked J are my judgement.

| Check | Limit | Basis |
|---|---|---|
| Integrated loudness | -14 LUFS, ±0.5 | Spotify playback level [1]. AES TD1008 gives -16 for music [2] |
| Stations against each other | 1 LU or less | task |
| True peak | -1 dBTP or lower | [2]. [1] asks -2 for masters over -14 |
| Clipped samples, clicks | 0 | — |
| Limiter gain reduction, 99th percentile | 6 dB or less | [3] |
| Mono sum below 120 Hz | loses 1 dB or less | J. [4] asks mono bass, up to 250 Hz |
| Breakdown against drop (with drums) | -10 to -2 LU | [5] (quieter); the numbers are J |
| Bass against kick, 60-120 Hz, drop | -9 to +3 dB | [6]; J |
| Bass 20-60 Hz against its 60-120 Hz | 0 dB or less | [6]; J |
| Pad against kick, RMS, drop (not `shingo-nakamura`) | -4 dB or less | J |
| Lead against pad (no lead: sequence against pad) | 0 dB or more | J |
| Clap against kick, RMS, drop | -24 to -8 dB | J |
| Louder hat against kick, RMS, drop | -30 to -14 dB | J |

The clap and hat limits are wide. RMS reads low for short hits. I set them after I saw the first
measurements. Spectrum and stereo width are reported and have no limit.

I read search summaries only, not the pages.

1. <https://support.spotify.com/artists/article/loudness-normalization/>
2. <https://www.pro-tools-expert.com/production-expert-1/aes-update-loudness-recommendations-for-audio-only-streaming>
3. <https://www.soundonsound.com/techniques/increasing-loudness-dance-music-production>
4. <https://www.masteringthemix.com/pages/how-to-mix-low-end>
5. <https://www.musicradar.com/tuition/tech/creating-a-club-track-10-mix-and-arrangement-tips-175793>
6. <https://www.soundonsound.com/techniques/mix-tips-kick-bass>

[3], [5] and [6] come from `docs/styles/` (branch `docs/style-guides`), not from my searches.

## Order of work

1. Measure. Write the WAV with `mix_clip.py` before you change anything.
2. Fix the balance first: kick, bass, clap and hats, lead, pad.
3. Then set the loudness. Use `limiter` (`00` = x1, `FF` = x4). At `FF`, raise all parts.
4. Measure again. A change of one part moves the loudness.

## What the profile does

| To do | Use | Note |
|---|---|---|
| Part level | `volume` in `[inst]` | does not change the sends |
| Level with sends | `vol` in `[part]`, `pad_vol`, `lead_vol` | 7F is the top |
| Station level | `limiter` | |
| Bass weight | `SUB = 00`, `bell = 90 4` | |
| Quiet breakdown too quiet | open `CUTOFF` of the part, or `lpf` of the section | |
| True peak too high | longer `ATTACK`, less `RESO` on the sharpest part | `seq.RESO` in `[vary]` overrides `RESO` |

To find the part that makes a peak, render it alone: `mix-render STATION SEED FROM SECONDS out.f32 out.log MASK`.
A muted note becomes a note-off. A note at velocity 0 still sounds.
