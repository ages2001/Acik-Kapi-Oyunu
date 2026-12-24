#!/usr/bin/env python3
"""sndchk.py REC.WAV REF(any film) : the recording of the VM's sound card against the film's own sound.
Finds each stretch of sound, its place in the reference and the gaps in it."""
import sys, subprocess, numpy as np
def load(f, fmt=()):
    r = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", *fmt, "-i", f, "-ac", "1", "-ar", "11025", "-f", "s16le", "-"], capture_output=True).stdout
    return np.frombuffer(r, np.int16).astype(np.float64)
a = load(sys.argv[1]); b = load(sys.argv[2]); R = 11025
print("recording %.1f s, peak %d; reference %.1f s, peak %d" % (len(a) / R, np.abs(a).max() if len(a) else 0, len(b) / R, np.abs(b).max()))
w = 110; e = np.array([np.abs(a[i:i + w]).max() for i in range(0, len(a) - w, w)]); on = e > 40
idx = np.flatnonzero(on)
if not len(idx): sys.exit("silence")
s0, s1 = idx[0] * w, (idx[-1] + 1) * w; print("sound from %.2f to %.2f s of the recording (%.2f s)" % (s0 / R, s1 / R, (s1 - s0) / R))
gaps = []; g = None
for i in range(idx[0], idx[-1] + 1):
    if not on[i] and g is None: g = i
    if on[i] and g is not None:
        if i - g >= 1: gaps.append((g * w / R, (i - g) * w / R))
        g = None
print("silent places inside: %d, %.2f s together, longest %.2f s" % (len(gaps), sum(x[1] for x in gaps), max([x[1] for x in gaps] or [0])))
# place of 0.5 s pieces in the reference (cross correlation)
n = R // 2; F = np.fft.rfft
out = []
for p in range(s0, s1 - n, n):
    x = a[p:p + n]; x = x - x.mean()
    if np.abs(x).max() < 100: out.append("  %6.2f silence" % ((p - s0) / R)); continue
    L = len(b) + n; c = np.fft.irfft(F(b, L) * np.conj(F(x, L)), L)[:len(b)]
    cs = np.cumsum(np.concatenate([[0], b * b])); k = int(np.argmax(c)); en = cs[min(len(b), k + n)] - cs[k]
    out.append("  %6.2f -> %6.2f match %.3f" % ((p - s0) / R, k / R, c[k] / (np.sqrt((x * x).sum() * en) + 1e-9)))
print("\n".join(out[:int(sys.argv[3]) if len(sys.argv) > 3 else 60]))
