#!/usr/bin/env python3
"""where.py OFFSET...: which function of REXDX.DLL (hex offsets from its base)"""
import re, subprocess, sys, glob, bisect
R = '/home/claude/wt/games/build/obj/'
import pefile
BASE = pefile.PE('/home/claude/wt/games/bin/x86/REXDX.dll', fast_load=True).OPTIONAL_HEADER.ImageBase
pub = {}
for l in open(R + 'REXDX.map', errors='replace'):
    m = re.match(r'^([0-9a-f]{8})[+*]?\s+(\S+)', l)
    if m: pub[m.group(2)] = int(m.group(1), 16) - BASE
T = []
for o in glob.glob(R + 'nt31-d*.obj') + glob.glob(R + 'nt31-dsound.obj'):
    if not re.search(r'nt31-(dx\w+|d3d9|d3d8|dsound|ddraw|dinput|dsfx)\.obj$', o): continue
    f = []
    for l in subprocess.run(['/opt/watcom/binl64/wdis', o], capture_output=True, text=True, errors='replace').stdout.splitlines():
        m = re.match(r'^([0-9A-F]+)\s+([A-Za-z_]\w*(?:@\d+)?):', l)
        if m and not m.group(2).startswith('L$'): f.append((int(m.group(1), 16), m.group(2)))
    b = next((pub[n] - a for a, n in f if n in pub), None)
    if b is not None: T += [(a + b, n, o.split('nt31-')[1][:-4]) for a, n in f]
T.sort()
for x in sys.argv[1:]:
    v = int(x, 16); i = bisect.bisect_right([t[0] for t in T], v) - 1
    print('%6x  %s:%s+%x' % (v, T[i][2], T[i][1], v - T[i][0]) if i >= 0 else x)
