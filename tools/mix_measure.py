#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Measures the stations and checks them against the targets of docs/MIXING.md.
usage: mix_measure.py [--render build/mix-render] [--seeds 1 2 3] [--json FILE] [--jobs N] STATION..."""
import argparse
import json
import os
import statistics
import subprocess
import sys
import tempfile
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from scipy.signal import butter, sosfilt

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from loudness import RATE, block_power, integrated, lufs, true_peak  # noqa: E402

INSTS = ["kick", "clap", "hat", "openhat", "bass", "seq", "pad", "lead", "riser", "stab", "crash"]
BANDS = [20, 60, 120, 250, 500, 2000, 5000, 10000, 20000]
LONG, MID_FROM, MID_LEN = 480, 1500, 150   # seconds: a whole cycle of any station, then a later place
PART = 300                                 # the parts alone: intro to breakdown of every station with drums
PROBE = 0x18                               # master fader of the render that stays under the limiter
FADER = 0xC0


def render(binary, station, seed, start, seconds, mask=0x7FF, master=None):
    with tempfile.TemporaryDirectory() as d:
        out, log = os.path.join(d, "a.f32"), os.path.join(d, "a.log")
        cmd = [binary, station, str(seed), str(start), str(seconds), out, log, "%x" % mask]
        if master is not None:
            cmd.append("%x" % master)
        done = subprocess.run(cmd, check=True, env=dict(os.environ, TMPDIR=d), stderr=subprocess.PIPE, text=True)
        if done.stderr:   # a sample that did not load gives a wrong level
            raise RuntimeError(done.stderr)
        x = np.fromfile(out, dtype=np.float32).reshape(-1, 2)
        lines = open(log).read().split("\n")
    limiter = int(lines[0].split()[1])
    marks = [(int(a), b) for a, b in (ln.split() for ln in lines[1:] if ln)]
    return x, marks, limiter


def sections(x, marks):
    """section name -> the samples of all its stretches, joined."""
    out = {}
    for (at, name), (end, _) in zip(marks, marks[1:] + [(len(x), "")]):
        if end - at >= RATE:
            out.setdefault(name, []).append(x[at:end])
    return {k: np.concatenate(v) for k, v in out.items()}


def spectrum(x):
    """Power per band of the sum of both channels' powers."""
    n = 8192
    win = np.hanning(n)
    total = np.zeros(n // 2 + 1)
    for at in range(0, len(x) - n + 1, n):
        total += (np.abs(np.fft.rfft(x[at:at + n] * win[:, None], axis=0)) ** 2).sum(axis=1)
    freq = np.fft.rfftfreq(n, 1 / RATE)
    return np.array([total[(freq >= lo) & (freq < hi)].sum() for lo, hi in zip(BANDS, BANDS[1:])])


def band_db(x, lo, hi):
    sos = butter(4, [lo, hi], "bandpass", fs=RATE, output="sos")
    y = sosfilt(sos, x.astype(np.float64), axis=0)
    return 10 * np.log10(max(float((y * y).mean()), 1e-20))


def rms_db(x):
    return 10 * np.log10(max(float((x.astype(np.float64) ** 2).mean()), 1e-20))


def stereo(x):
    """Side against mid (dB), and what a mono sum loses below 120 Hz (dB)."""
    x = x.astype(np.float64)
    mid, side = (x[:, 0] + x[:, 1]) / 2, (x[:, 0] - x[:, 1]) / 2
    width = 10 * np.log10(max((side ** 2).mean(), 1e-20) / max((mid ** 2).mean(), 1e-20))
    low = sosfilt(butter(4, 120, "lowpass", fs=RATE, output="sos"), x, axis=0)
    mono = ((low[:, 0] + low[:, 1]) / 2) ** 2
    loss = 10 * np.log10(max(mono.mean(), 1e-20) / max((low ** 2).mean(), 1e-20))
    return float(width), float(loss)


def clicks(x):
    """Steps in the audio at a 256-frame block edge with smooth audio on both sides (tests/test_radio.cpp)."""
    m = x.mean(axis=1).astype(np.float64)
    bend = np.abs(np.diff(m, 2))   # bend[i] is centred on m[i + 1]
    count = 0
    for edge in range(256, len(m) - 20, 256):
        jump = min(bend[edge - 2], bend[edge - 1])
        if jump < 0.04:
            continue
        around = max(bend[edge - 1 - i] for i in range(2, 17))
        around = max(around, max(bend[edge + i - 2] for i in range(2, 17)))
        count += around < jump / 3
    return int(count)


def limiter_work(y, probe, limiter):
    """Gain reduction in dB per 10 ms: the peak of the linear signal against the peak of the output. Counts the
    follower and the soft clip behind it."""
    linear = probe.astype(np.float64) * (FADER / PROBE) * (1 + limiter / 255 * 3)
    n = len(y) // 480 * 480
    top = lambda a: np.abs(a[:n]).reshape(-1, 480 * 2).max(axis=1)
    a, b = top(linear), top(y.astype(np.float64))
    use = b > 0.01
    gr = 20 * np.log10(a[use] / b[use])
    return {"p50": float(np.percentile(gr, 50)), "p99": float(np.percentile(gr, 99)), "max": float(gr.max())}


def measure_full(binary, station, seed):
    x, marks, limiter = render(binary, station, seed, 0, LONG)
    probe, _, _ = render(binary, station, seed, 0, LONG, master=PROBE)
    parts = sections(x, marks)
    later, later_marks, _ = render(binary, station, seed, MID_FROM, MID_LEN)
    spec = spectrum(x)
    width, mono_loss = stereo(x)
    out = {
        "lufs": integrated(x), "lufs_later": integrated(later),
        "short_max": float(lufs(block_power(x, 3.0)).max()),
        "tp": max(true_peak(x), true_peak(later)),
        "peak": float(20 * np.log10(max(np.abs(x).max(), np.abs(later).max()))),
        "clipped": int((np.abs(x) >= 0.999).sum() + (np.abs(later) >= 0.999).sum()),
        "gr": limiter_work(x, probe, limiter),
        "bands": (10 * np.log10(spec / spec.sum() + 1e-20)).round(1).tolist(),
        "width": width, "mono_loss": mono_loss,
        "clicks": clicks(x) + clicks(later),
        "sections": {k: integrated(v) for k, v in parts.items()},
        "later_sections": sorted({n for _, n in later_marks}),
    }
    return out


def measure_part(binary, station, seed, inst):
    x, marks, _ = render(binary, station, seed, 0, LONG if station in NO_DRUMS else PART, mask=1 << inst)
    if not np.abs(x).max() > 1e-4:
        return None
    parts = sections(x, marks)
    out = {"lufs": integrated(x), "tp": true_peak(x), "clicks": clicks(x),
           "gain": {}}
    width, mono_loss = stereo(x)
    out.update(width=width, mono_loss=mono_loss)
    spec = spectrum(x)
    out["bands"] = (10 * np.log10(spec / spec.sum() + 1e-20)).round(1).tolist()
    for name, v in parts.items():
        out["gain"][name] = {"lufs": integrated(v), "rms": rms_db(v), "low": band_db(v, 40, 200),
                             "punch": band_db(v, 60, 120), "sub": band_db(v, 20, 60)}
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--render", default="build/mix-render")
    ap.add_argument("--seeds", type=int, nargs="+", default=[1, 2, 3])
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--json")
    ap.add_argument("--no-parts", action="store_true")
    ap.add_argument("stations", nargs="+")
    a = ap.parse_args()
    binary = os.path.abspath(a.render)
    # Memory: about 2.5 GB for a whole mix and 1 GB for a part, so the two have pools of their own.
    with ProcessPoolExecutor(min(a.jobs, 2)) as pool:
        full = {(s, n): pool.submit(measure_full, binary, s, n) for s in a.stations for n in a.seeds}
        full = {k: v.result() for k, v in full.items()}
    with ProcessPoolExecutor(a.jobs) as pool:
        part = {} if a.no_parts else {(s, n, i): pool.submit(measure_part, binary, s, n, i)
                                      for s in a.stations for n in a.seeds for i in range(len(INSTS))}
        result = {}
        for s in a.stations:
            result[s] = {"seeds": {n: full[s, n] for n in a.seeds},
                         "parts": {INSTS[i]: {n: part[s, n, i].result() for n in a.seeds}
                                   for i in range(len(INSTS)) if part}}
    if a.json:
        with open(a.json, "w") as f:
            json.dump(result, f)
    sys.exit(report(result))


# ── report and checks ──
def med(values):
    values = [v for v in values if v is not None and np.isfinite(v)]
    return statistics.median(values) if values else None


def rng(values):
    values = [v for v in values if v is not None and np.isfinite(v)]
    return "%.1f [%.1f %.1f]" % (statistics.median(values), min(values), max(values)) if values else "-"


def part_value(parts, inst, section, key, seed):
    p = parts.get(inst, {}).get(seed)
    if p is None or section not in p["gain"] or p["gain"][section]["rms"] < -90:   # the part does not play there
        return None
    return p["gain"][section][key]


def balance(station, r):
    """The part balances of the drop, dB, per seed."""
    parts, seeds = r["parts"], list(r["seeds"])
    out = {}
    if not parts:
        return out

    def diff(a, b, key, section="drop"):
        v = []
        for n in seeds:
            x, y = part_value(parts, a, section, key, n), part_value(parts, b, section, key, n)
            v.append(None if x is None or y is None else x - y)
        return v

    out["bass-kick 60-120"] = diff("bass", "kick", "punch")
    out["bass-kick 40-200"] = diff("bass", "kick", "low")
    out["bass sub-punch"] = [None if part_value(parts, "bass", "drop", "sub", n) is None else
                             part_value(parts, "bass", "drop", "sub", n) - part_value(parts, "bass", "drop", "punch", n)
                             for n in seeds]
    out["pad-kick"] = diff("pad", "kick", "rms")
    out["clap-kick"] = diff("clap", "kick", "rms")
    closed, opened = diff("hat", "kick", "rms"), diff("openhat", "kick", "rms")
    out["hats-kick"] = [max((v for v in pair if v is not None), default=None) for pair in zip(closed, opened)]
    out["lead-pad"] = diff("lead", "pad", "rms")
    out["seq-pad"] = diff("seq", "pad", "rms")
    return out


def report(result):
    bad = 0
    loud = {s: med([v["lufs"] for v in r["seeds"].values()]) for s, r in result.items()}
    for s, r in result.items():
        v = list(r["seeds"].values())
        print("== %s (median [min max], n=%d seeds)" % (s, len(v)))
        for key, name in (("lufs", "LUFS-I cycle"), ("lufs_later", "LUFS-I later"), ("short_max", "short-term max"),
                          ("tp", "true peak dBTP"), ("peak", "sample peak dBFS"), ("width", "side-mid dB"),
                          ("mono_loss", "mono loss <120 Hz")):
            print("  %-18s %s" % (name, rng([x[key] for x in v])))
        print("  %-18s p50 %s  p99 %s  max %s" % (("limiter GR dB",) + tuple(rng([x["gr"][k] for x in v])
                                                                            for k in ("p50", "p99", "max"))))
        print("  %-18s clipped %d  clicks %d" % ("", sum(x["clipped"] for x in v), sum(x["clicks"] for x in v)))
        print("  %-18s %s" % ("sections LUFS-I", "  ".join(
            "%s %.1f" % (k, med([x["sections"].get(k) for x in v]))
            for k in ("intro", "build", "drop", "breakdown") if any(k in x["sections"] for x in v))))
        print("  %-18s %s" % ("bands dB of total", " ".join(
            "%d:%.0f" % (BANDS[i], med([x["bands"][i] for x in v])) for i in range(len(BANDS) - 1))))
        for name, values in balance(s, r).items():
            if med(values) is not None:
                print("  %-18s %s" % (name, rng(values)))
        for inst, p in r["parts"].items():
            q = [x for x in p.values() if x]
            if q:
                print("    %-8s LUFS %6.1f  TP %6.1f  side-mid %6.1f  mono<120 %5.1f  clicks %d  drop rms %s" % (
                    inst, med([x["lufs"] for x in q]), med([x["tp"] for x in q]), med([x["width"] for x in q]),
                    med([x["mono_loss"] for x in q]), sum(x["clicks"] for x in q),
                    rng([x["gain"].get("drop", {}).get("rms") for x in q])))
        for ok, what in checks(s, r, loud):
            bad += not ok
            print("  %s %s" % ("ok:  " if ok else "FAIL:", what))
    values = [x for x in loud.values() if x is not None]
    spread = max(values) - min(values)
    ok = spread <= 1.0
    bad += not ok
    print("%s stations within %.2f LU of each other (limit 1.0, n=%d)" % ("ok:  " if ok else "FAIL:", spread, len(values)))
    return 1 if bad else 0


# The targets. docs/MIXING.md gives the reason for each.
TARGET_LUFS, TOLERANCE = -14.0, 0.5
NO_DRUMS = {"tangerine-dream"}
FEATURED_PAD = {"shingo-nakamura"}


def checks(station, r, loud):
    v = list(r["seeds"].values())
    m = lambda key: med([x[key] for x in v])
    yield abs(loud[station] - TARGET_LUFS) <= TOLERANCE, "loudness %.1f LUFS (target %.0f +-%.1f)" % (loud[station], TARGET_LUFS, TOLERANCE)
    tp = max(x["tp"] for x in v)
    yield tp <= -1.0, "true peak %.1f dBTP (limit -1)" % tp
    yield sum(x["clipped"] for x in v) == 0, "no clipped samples"
    gr = med([x["gr"]["p99"] for x in v])
    yield gr <= 6.0, "limiter p99 %.1f dB (limit 6)" % gr
    yield sum(x["clicks"] for x in v) == 0, "no clicks"
    yield m("mono_loss") >= -1.0, "mono sum below 120 Hz loses %.1f dB (limit 1)" % -m("mono_loss")
    sec = {k: med([x["sections"].get(k) for x in v]) for k in ("drop", "breakdown")}
    if station not in NO_DRUMS and sec["breakdown"] is not None:
        d = sec["breakdown"] - sec["drop"]
        yield -10.0 <= d <= -2.0, "breakdown %+.1f LU against the drop (-10 to -2)" % d
    b = {k: med(x) for k, x in balance(station, r).items()}
    if station not in NO_DRUMS and b.get("bass-kick 60-120") is not None:
        yield -9 <= b["bass-kick 60-120"] <= 3, "bass %+.1f dB against the kick at 60-120 Hz (-9 to +3)" % b["bass-kick 60-120"]
    for key, low, high in (("clap-kick", -24, -8), ("hats-kick", -30, -14)):
        if station not in NO_DRUMS and b.get(key) is not None:
            yield low <= b[key] <= high, "%s %+.1f dB, RMS in the drop (%d to %d)" % (key, b[key], low, high)
    if b.get("bass sub-punch") is not None:
        yield b["bass sub-punch"] <= 0, "bass 20-60 Hz %+.1f dB against its 60-120 Hz (limit 0)" % b["bass sub-punch"]
    if b.get("pad-kick") is not None and station not in FEATURED_PAD:
        yield b["pad-kick"] <= -4, "pad %+.1f dB against the kick (limit -4)" % b["pad-kick"]
    if b.get("lead-pad") is not None:
        yield b["lead-pad"] >= 0, "lead %+.1f dB against the pad (limit 0)" % b["lead-pad"]
    elif b.get("seq-pad") is not None:
        yield b["seq-pad"] >= 0, "sequence %+.1f dB against the pad (limit 0)" % b["seq-pad"]


if __name__ == "__main__":
    main()
