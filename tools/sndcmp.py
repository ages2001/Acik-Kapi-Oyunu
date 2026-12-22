#!/usr/bin/env python3
"""sndcmp.py - what is in a recording of DSTEST.EXE (or any sound)

by ages2001

    sndcmp.py FILE.WAV [quiet=200] [gap=0.12]

The recording (QEMU: -audiodev wav,...) is cut at its silences; for every
piece it prints start, length, and per channel the strongest tones, their
amplitude (1.0 = full scale) and the steepest jump between two samples
compared with what the tones themselves can do - a gap or a repeat in a
stream shows there.
"""
import sys

import numpy as np


def load(path):
    b = open(path, "rb").read()
    at = b.find(b"data")
    ch, rate = int.from_bytes(b[22:24], "little"), int.from_bytes(b[24:28], "little")
    a = np.frombuffer(b[at + 8:at + 8 + (len(b) - at - 8) // (2 * ch) * 2 * ch], dtype="<i2").reshape(-1, ch)
    return rate, a.astype(float)


def tones(x, rate):
    n = len(x)
    if n < 256:
        return []
    s = np.abs(np.fft.rfft(x * np.hanning(n))) * 4 / n / 32768
    r = []
    top = s.max()
    while len(r) < 3 and top > 0:
        i = int(s.argmax())
        if s[i] < top * 0.1 or s[i] < 0.002:
            break
        lo, hi = max(i - 3, 0), min(i + 4, len(s))
        r.append((i * rate / n, float(np.sqrt((s[lo:hi] ** 2).sum() / 1.5))))
        w = max(8, int(20 * n / rate))
        s[max(i - w, 0):i + w] = 0
    return r


def main():
    opt = dict(a.split("=") for a in sys.argv[2:] if "=" in a)
    quiet, gap = float(opt.get("quiet", 200)), float(opt.get("gap", 0.12))
    rate, a = load(sys.argv[1])
    loud = np.abs(a).max(axis=1) > quiet
    at = np.flatnonzero(loud)
    print("%s: %d Hz, %.2f s, peak %d" % (sys.argv[1], rate, len(a) / rate, np.abs(a).max() if len(a) else 0))
    if not len(at):
        print("  silence")
        return
    cut = np.flatnonzero(np.diff(at) > gap * rate)
    for i, (s, e) in enumerate(zip(np.r_[at[0], at[cut + 1]], np.r_[at[cut], at[-1]])):
        p = a[s:e + 1]
        print("  %2d: %7.3f s, %4.0f ms" % (i + 1, s / rate, len(p) * 1000 / rate), end="")
        for c in range(a.shape[1]):
            t = tones(p[:, c], rate)
            jump = np.abs(np.diff(p[:, c])).max() / 32768 if len(p) > 1 else 0
            can = sum(amp * 2 * np.pi * hz / rate for hz, amp in t)
            print(" | %s %s jump %.3f (%.3f)" % ("LR"[c] if a.shape[1] == 2 else "-", ", ".join("%.0f Hz %.3f" % x for x in t) or "silent", jump, can), end="")
        print()


main()
