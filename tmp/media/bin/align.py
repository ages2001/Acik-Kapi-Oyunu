#!/usr/bin/env python3
"""align.py RECORDING.WAV FILM.WAV [SLICE_MS] : which part of the film's sound each part of the recording is (any sound, by correlation)"""
import sys, wave, numpy as np
def rd(p):
    w = wave.open(p); n = w.getnframes(); a = np.frombuffer(w.readframes(n), np.int16).astype(np.float32).reshape(-1, w.getnchannels()).mean(1); return a, w.getframerate()
r, fr = rd(sys.argv[1]); f, ff = rd(sys.argv[2]); assert fr == ff
# both to 11025 Hz
k = 4; r = r[:len(r) // k * k].reshape(-1, k).mean(1); f = f[:len(f) // k * k].reshape(-1, k).mean(1); fs = fr / k
n = int(fs * (int(sys.argv[3]) if len(sys.argv) > 3 else 250) / 1000); N = 1
while N < len(f) + n: N *= 2
F = np.fft.rfft(f, N); cs = np.concatenate([[0], np.cumsum(f.astype(np.float64) ** 2)])
runs = []
for i in range(0, len(r) - n + 1, n):
    s = r[i:i + n]; e = float((s * s).sum())
    if e / n < 9: cur = None
    else:
        c = np.fft.irfft(F * np.conj(np.fft.rfft(s, N)), N)[:len(f) - n + 1]; le = cs[n:] - cs[:-n]; j = int(np.argmax(c / np.sqrt(np.maximum(le, n * 25.0))))
        ee = cs[j + n] - cs[j]; q = c[j] / np.sqrt(max(ee * e, 1e-9)); cur = (j - i, q, np.sqrt(e / max(ee, 1e-9))) if q > 0.6 else ('?', q, 0)
    if runs and runs[-1][2] is not None and cur is not None and runs[-1][2] != '?' and cur[0] != '?' and abs(runs[-1][2] - cur[0]) <= 12: runs[-1][1] = i + n; runs[-1][3].append(cur[1]); runs[-1][4].append(cur[2])
    elif runs and ((cur is None and runs[-1][2] is None) or (cur is not None and cur[0] == '?' and runs[-1][2] == '?')): runs[-1][1] = i + n
    else: runs.append([i, i + n, None if cur is None else cur[0], [] if cur is None else [cur[1]], [] if cur is None else [cur[2]]])
for a, b, o, q, g in runs:
    if o is None: print("%7.2f - %7.2f s  silent" % (a / fs, b / fs))
    elif o == '?': print("%7.2f - %7.2f s  not the film's sound" % (a / fs, b / fs))
    else: print("%7.2f - %7.2f s  film %6.2f - %6.2f s, correlation %.3f, level %.2f" % (a / fs, b / fs, (a + o) / fs, (b + o) / fs, min(q), float(np.median(g))))
