#!/usr/bin/env python3
"""sweep.py REC.WAV F0 K [LEN] : a sweep of frequency F0 + 2*K*t (sin(2 pi (F0 t + K t^2))) in the recording: where in the film each
moment is, from its frequency; gaps; and how fast it runs"""
import sys, wave, numpy as np
w = wave.open(sys.argv[1]); R = w.getframerate(); ch = w.getnchannels(); a = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float).reshape(-1, ch)[:, 0]
F0, K = float(sys.argv[2]), float(sys.argv[3]); L = float(sys.argv[4]) if len(sys.argv) > 4 else 10
n = 2048; hop = 441; win = np.hanning(n); out = []
for p in range(0, len(a) - n, hop):
    x = a[p:p + n]; amp = np.abs(x).max()
    if amp < 300: out.append((p / R, -1, amp)); continue
    s = np.abs(np.fft.rfft(x * win)); k = int(np.argmax(s[3:])) + 3
    if k < len(s) - 1: d = (s[k + 1] - s[k - 1]) / (2 * (2 * s[k] - s[k - 1] - s[k + 1]) + 1e-9)
    else: d = 0
    f = (k + d) * R / n; pur = (s[max(0, k - 3):k + 4] ** 2).sum() / (s ** 2).sum()
    t = (f - F0) / (2 * K); out.append((p / R, t if pur > 0.9 and -0.1 < t < L + 0.1 else -2, amp))
# runs: film time minus recording time stays the same
runs = []; cur = None
for t, f, amp in out:
    if f < 0:
        if cur and t - cur[1] > 0.05: runs.append(cur); cur = None
        continue
    if cur and abs((f - t) - cur[4]) < 0.03: cur[1] = t; cur[3] = f; cur[4] = 0.8 * cur[4] + 0.2 * (f - t); cur[5] += 1
    else:
        if cur: runs.append(cur)
        cur = [t, t, f, f, f - t, 1]
if cur: runs.append(cur)
for r in runs:
    if r[5] >= 8: print("recording %7.2f - %7.2f s: film %6.2f - %6.2f s" % (r[0], r[1], r[2], r[3]))
