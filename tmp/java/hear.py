#!/usr/bin/env python3
"""hear.py FILE.wav : what a recording holds - for each half second with sound: its loudness and strongest frequency"""
import sys, wave, numpy as np
w = open(sys.argv[1], 'rb').read(); d = np.frombuffer(w[44:44 + (len(w) - 44) // 4 * 4], '<i2').reshape(-1, 2).astype(float).mean(1); r = 44100
print('%.1f s recorded, peak %d' % (len(d) / r, abs(d).max() if len(d) else 0)); n = r // 2; run = []
for i in range(0, len(d) - n + 1, n):
    x = d[i:i + n]; e = (x ** 2).mean() ** .5
    if e < 20: continue
    s = abs(np.fft.rfft(x * np.hanning(n))); k = int(s[4:].argmax()) + 4; run.append((i / r, e, k * r / n))
for t, e, f in run[:int(sys.argv[2]) if len(sys.argv) > 2 else 40]: print('%7.1f s  loudness %6.0f  strongest %7.1f Hz' % (t, e, f))
print(len(run), 'half seconds with sound')
