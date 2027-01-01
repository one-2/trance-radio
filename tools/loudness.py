#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Loudness (ITU-R BS.1770-4) and true peak of 48000 Hz audio, shape (frames, channels).
`loudness.py` with no argument tests both on signals of known level."""
import sys

import numpy as np
from scipy.signal import lfilter, resample_poly

RATE = 48000
# The two filters of K-weighting at 48000 Hz, from tables 1 and 2 of BS.1770.
SHELF = ([1.53512485958697, -2.69169618940638, 1.19839281085285], [1.0, -1.69065929318241, 0.73248077421585])
HIGHPASS = ([1.0, -2.0, 1.0], [1.0, -1.99004745483398, 0.99007225036621])


class Meter:
    """Takes audio in blocks of any size. Keeps one number per 100 ms, so its memory does not grow with the audio."""

    HOP = RATE // 10

    def __init__(self):
        self.state = None
        self.rest = np.zeros(0)
        self.hops = []

    def push(self, x):
        if x.ndim == 1:
            x = x[:, None]
        if self.state is None:
            self.state = [np.zeros((2, x.shape[1])), np.zeros((2, x.shape[1]))]
        y, self.state[0] = lfilter(*SHELF, x.astype(np.float64), axis=0, zi=self.state[0])
        y, self.state[1] = lfilter(*HIGHPASS, y, axis=0, zi=self.state[1])
        energy = np.concatenate([self.rest, (y * y).sum(axis=1)])
        n = len(energy) // self.HOP
        self.hops.extend(energy[:n * self.HOP].reshape(n, self.HOP).sum(axis=1))
        self.rest = energy[n * self.HOP:]

    def block_power(self, seconds):
        """K-weighted power, channels summed, of each block. A block starts every 100 ms."""
        k = int(round(seconds * 10))
        total = np.concatenate([[0.0], np.cumsum(self.hops)])
        return (total[k:] - total[:-k]) / (k * self.HOP)

    def integrated(self):
        """Gated loudness: blocks of 400 ms, absolute gate -70 LUFS, relative gate -10 LU."""
        p = self.block_power(0.4)
        p = p[lufs(p) > -70]
        if not len(p):
            return -np.inf
        p = p[lufs(p) > lufs(p.mean()) - 10]
        return float(lufs(p.mean()))


def metered(x):
    m = Meter()
    for at in range(0, len(x), 5 * RATE):
        m.push(x[at:at + 5 * RATE])
    return m


def block_power(x, seconds):
    return metered(x).block_power(seconds)


def lufs(power):
    return -0.691 + 10 * np.log10(np.maximum(power, 1e-20))


def integrated(x):
    return metered(x).integrated()


def true_peak(x):
    """dBTP: the largest sample after 4 times oversampling, channel by channel."""
    if x.ndim == 1:
        x = x[:, None]
    top = 0.0
    for c in range(x.shape[1]):
        for at in range(0, len(x), 10 * RATE):
            part = x[max(at - 64, 0):at + 10 * RATE + 64, c].astype(np.float64)
            top = max(top, np.abs(resample_poly(part, 4, 1)).max())
    return float(20 * np.log10(max(top, 1e-10)))


def selftest():
    def sine(freq, dbfs, seconds, phase=0.0):
        t = np.arange(int(seconds * RATE)) / RATE
        return 10 ** (dbfs / 20) * np.sin(2 * np.pi * freq * t + phase)

    def faded(x):   # an abrupt start rings in the oversampling filter, as it would in a converter
        ramp = np.minimum(1, np.arange(len(x)) / 480)
        return x * ramp * ramp[::-1]

    def stereo(m):
        return np.stack([m, m], axis=1)

    cases = [
        ("997 Hz 0 dBFS, one channel: -3.01", integrated(np.stack([sine(997, 0, 20), np.zeros(20 * RATE)], 1)), -3.01),
        ("1 kHz -23 dBFS stereo: -23.0 (EBU 3341 case 1)", integrated(stereo(sine(1000, -23, 20))), -23.0),
        ("1 kHz -33 dBFS stereo: -33.0 (EBU 3341 case 2)", integrated(stereo(sine(1000, -33, 20))), -33.0),
        ("-36, -23, -36: the gate gives -23.0 (EBU 3341 case 3)",
         integrated(stereo(np.concatenate([sine(1000, -36, 10), sine(1000, -23, 60), sine(1000, -36, 10)]))), -23.0),
        ("-72, -36, -23, -36, -72: -23.0 (EBU 3341 case 4)",
         integrated(stereo(np.concatenate([sine(1000, d, s) for d, s in
                                           ((-72, 10), (-36, 10), (-23, 60), (-36, 10), (-72, 10))]))), -23.0),
        ("true peak, fs/4 at 45 degrees, sample peak -3.01: 0.0", true_peak(faded(sine(12000, 0, 2, np.pi / 4))), 0.0),
        ("true peak, 997 Hz -6 dBFS: -6.0", true_peak(faded(sine(997, -6, 2))), -6.0),
    ]
    noise = np.random.default_rng(1).standard_normal((10 * RATE, 2)) * 0.1
    odd = Meter()
    for at in range(0, len(noise), 7777):
        odd.push(noise[at:at + 7777])
    cases.append(("noise in blocks of 7777 frames: the same as in one block", odd.integrated(), integrated(noise)))

    failed = 0
    for name, got, want in cases:
        ok = abs(got - want) <= 0.1
        failed += not ok
        print(("ok:   " if ok else "FAIL: ") + "%s, got %.2f" % (name, got))
    return failed


if __name__ == "__main__":
    sys.exit(1 if selftest() else 0)
