#!/usr/bin/env python3
"""glcmp.py A B [SHOW] - compares two files of GLCMP.EXE (src/test/glcmp.c) scene by scene
by the Retro Driver Consortium (initial development: ages2001)

Prints how many pixels differ and the SHOW (12) worst scenes with their state.
Differences that are Mesa's: colours without perspective correction, a flat
second colour with perspective, no limit to 1 before fog."""
import sys, numpy as np
W, H = 160, 120; S = W * H * 9
a = np.fromfile(sys.argv[1], np.uint8); b = np.fromfile(sys.argv[2], np.uint8); n = min(len(a), len(b)) // S; d = open(sys.argv[1] + '.txt').read().split('\n'); R = []
for i in range(n):
    x, y = a[i * S:(i + 1) * S], b[i * S:(i + 1) * S]; c = np.abs(x[:W * H * 4].astype(int) - y[:W * H * 4].astype(int)).reshape(-1, 4)
    zx = np.frombuffer(x[W * H * 4:W * H * 8].tobytes(), '<u4').astype(float); zy = np.frombuffer(y[W * H * 4:W * H * 8].tobytes(), '<u4').astype(float); s = x[W * H * 8:] != y[W * H * 8:]
    R.append(((c[:, :3].max(1) > 24).mean() * 100, (c[:, 3] > 24).mean() * 100, (np.abs(zx - zy) / 2**32 > 1e-3).mean() * 100, s.mean() * 100, c[:, :3].mean(), i))
r = np.array(R); print('%d scenes; pixels that differ: colour %.2f %%, alpha %.2f %%, depth %.2f %%, stencil %.2f %%; mean colour difference %.2f' % ((n,) + tuple(r[:, :5].mean(0))))
print('scenes with more than 5 %% of the pixels different: colour %d, alpha %d, depth %d, stencil %d' % tuple((r[:, k] > 5).sum() for k in range(4)))
for q in sorted(R, key=lambda q: -max(q[:4]))[:int(sys.argv[3]) if len(sys.argv) > 3 else 12]: print('%5.1f %5.1f %5.1f %5.1f  %s' % (q[0], q[1], q[2], q[3], d[q[5]][:330]))
