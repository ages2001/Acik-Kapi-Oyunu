#!/usr/bin/env python3
"""sndcmp.py - what is in a recording of DSTEST.EXE (or any sound)

by the Retro Driver Consortium (initial development: ages2001)

    sndcmp.py FILE.WAV [quiet=200] [gap=0.12]
    sndcmp.py -two A.WAV B.WAV       the same sound? (MP3TEST and another decoder)

The recording (QEMU: -audiodev wav,...) is cut at its silences; for every
piece it prints start, length, and per channel the strongest tones, their
amplitude (1.0 = full scale) and the steepest jump between two samples
compared with what the tones themselves can do - a gap or a repeat in a
stream shows there.  -two looks for the shift that lays B over A and gives the
difference (1.0 = full scale), also the largest one over 1/20 s.
"""
import sys

import numpy as np


def load(path):
    b = open(path, "rb").read()
    at = b.find(b"data")
    ch, rate = int.from_bytes(b[22:24], "little"), int.from_bytes(b[24:28], "little")
    if b[34] == 8:
        n = (len(b) - at - 8) // ch * ch
        return rate, (np.frombuffer(b[at + 8:at + 8 + n], dtype="u1").reshape(-1, ch).astype(float) - 128) * 256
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


def two(fa, fb):
    ra, a = load(fa)
    rb, b = load(fb)
    print("%s: %d Hz, %d channels, %.3f s\n%s: %d Hz, %d channels, %.3f s" % (fa, ra, a.shape[1], len(a) / ra, fb, rb, b.shape[1], len(b) / rb))
    if ra != rb or a.shape[1] != b.shape[1]:
        print("different formats")
        return
    n = min(len(a), len(b), 1 << 19)
    # the loudest second of A (or a quarter of a short one), looked for in B
    x, y = a[:n, 0], b[:n, 0]
    k = ra if n > 4 * ra else n // 4
    p = np.cumsum(np.r_[0, x * x])
    at = int((p[k:] - p[:-k]).argmax())
    m = 1 << (n + k).bit_length()
    c = np.fft.irfft(np.fft.rfft(y, m) * np.conj(np.fft.rfft(x[at:at + k], m)), m)
    c = np.r_[c[-k:], c[:n]]                    # it may begin up to k samples before B does
    p = np.cumsum(np.r_[np.zeros(k + 1), y * y, np.zeros(k)])
    e = p[k:] - p[:-k]                          # what of B lies under it
    d = int((c / np.sqrt(e[:len(c)] + 1e4 * k)).argmax()) - k - at      # b[i + d] = a[i]
    s = max(0, -d)
    n = min(len(a) - s, len(b) - s - d)
    e = (a[s:s + n] - b[s + d:s + d + n]) / 32768
    w = ra // 20
    q = np.sqrt((e[:n // w * w] ** 2).reshape(-1, w * a.shape[1]).mean(axis=1))
    print("B is %d samples later; over %.3f s: RMS of A %.4f, of the difference %.6f, largest single difference %.5f, worst 1/20 s %.6f at %.2f s"
          % (d, n / ra, np.sqrt((a[s:s + n] ** 2).mean()) / 32768, np.sqrt((e ** 2).mean()), np.abs(e).max(), q.max(), q.argmax() / 20))


def main():
    if len(sys.argv) > 3 and sys.argv[1] == "-two":
        two(sys.argv[2], sys.argv[3])
        return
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


if __name__ == "__main__":
    main()
