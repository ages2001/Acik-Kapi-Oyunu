#!/usr/bin/env python3
"""dibcmp.py A B [NEAR] - compares two files of DIBTEST.EXE (src/test/dibtest.c) step by step
by the Retro Driver Consortium (initial development: ages2001)

A step is one byte for what was done, one for the section, 100 x 80 pixels of
three bytes and then the fourth bytes of the same pixels.  It differs when a
channel of a pixel is more than TOL (2: rounding) away; errors that a later step
copies on are counted again, so the first one matters.  NEAR (for "few"): so many
in a hundred pixels of a step may have another colour - Wine looks for the
nearest of a section's colours with five bits of each channel, REXSHIM and
Windows with all eight, and between two colours as near that decides."""
import sys
import numpy as np
W, H, TOL = 100, 80, 2; R = 2 + W * H * 4
NAME = ['own pixels', 'BitBlt', 'BitBlt', 'AlphaBlend', 'AlphaBlend', 'picture', 'picture', 'FillRect', 'clipping', 'Get/SetDIBits',
        'PatBlt', 'ExtTextOut opaque', 'single pixels', 'origin', 'Save/RestoreDC', 'picture of few bits', 'AND/OR/XOR', 'gradient or raw bytes']
a, b = (np.fromfile(f, np.uint8) for f in sys.argv[1:3]); n = min(len(a), len(b)) // R; bad = []; worst = 0; cnt = [0, 0]
NEAR = float(sys.argv[3]) if len(sys.argv) > 3 else 0; near = most = 0
for i in range(n):
    x, y = a[i * R:(i + 1) * R], b[i * R:(i + 1) * R]; e = np.abs(x[2:].astype(int) - y[2:].astype(int)); c = W * H * 3
    for k, d in ((0, e[:c].reshape(-1, 3).max(1)), (1, e[c:])):
        worst = max(worst, d[d <= TOL].max() if (d <= TOL).any() else 0)
        if not (d > TOL).any(): continue
        if NEAR and not k and x[1] >= 2 and (d > TOL).mean() * 100 <= NEAR: near += 1; most = max(most, (d > TOL).mean() * 100); continue
        cnt[k] += 1
        if len(bad) < 12:
            p = int(np.argwhere(d > TOL)[0][0]); v = (x[2 + p * 3:5 + p * 3].tolist(), y[2 + p * 3:5 + p * 3].tolist()) if not k else (int(x[2 + c + p]), int(y[2 + c + p]))
            bad.append((i, NAME[x[0]], int(x[1]), int((d > TOL).sum()), 'fourth bytes' if k else 'pixels', int(d.max()), [p % W, p // W]) + v)
print('%d steps compared, %d differ in colour, %d in the fourth byte (rounding up to %d elsewhere)' % (n, cnt[0], cnt[1], worst))
if near: print('%d steps on sections of few colours with up to %.1f %% of the pixels in another colour as near' % (near, most))
for q in bad: print('  step %d %s on section %d: %d %s, by up to %d, first at %s: %s and %s' % q)
sys.exit(1 if bad else 0)
