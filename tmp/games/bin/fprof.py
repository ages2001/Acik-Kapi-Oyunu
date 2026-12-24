#!/usr/bin/env python3
"""fprof.py N [SECS] : sample the guest N times, REXDX's samples by function (names from its map), with the warmest 32-byte places of each"""
import socket, json, sys, time, re, struct, subprocess, glob, bisect
from collections import Counter
R = '/home/claude/wt/games/build/obj/'
import pefile
BASE = pefile.PE('/home/claude/wt/games/bin/x86/REXDX.dll', fast_load=True).OPTIONAL_HEADER.ImageBase
pub = {}
for l in open(R + 'REXDX.map', errors='replace'):
    m = re.match(r'^([0-9a-f]{8})[+*]?\s+(\S+)', l)
    if m: pub[m.group(2)] = int(m.group(1), 16) - BASE
T = []
for o in glob.glob(R + 'nt31-*.obj'):
    if not re.search(r'nt31-(dx\w+|d3d9|d3d8|dsound|ddraw|dinput|dsfx)\.obj$', o): continue
    f = []
    for l in subprocess.run(['/opt/watcom/binl64/wdis', o], capture_output=True, text=True, errors='replace').stdout.splitlines():
        m = re.match(r'^([0-9A-F]+)\s+([A-Za-z_]\w*(?:@\d+)?):', l)
        if m and not m.group(2).startswith('L$'): f.append((int(m.group(1), 16), m.group(2)))
    b = next((pub[n] - a for a, n in f if n in pub), None)
    if b is not None: T += [(a + b, n, o.split('nt31-')[1][:-4]) for a, n in f]
T.sort(); K = [t[0] for t in T]
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": c}}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r: return r['return']
        if 'error' in r: return ''
n = int(sys.argv[1]); dt = float(sys.argv[2]) if len(sys.argv) > 2 else 0.05
F = Counter(); P = {}; other = Counter()
for i in range(n):
    t = hmp('info registers'); e = int(re.search(r'EIP=([0-9a-f]+)', t).group(1), 16); cpl = int(re.search(r'CPL=(\d)', t).group(1))
    if BASE <= e < BASE + 0x100000 and cpl == 3:
        v = e - BASE; j = bisect.bisect_right(K, v) - 1; nm = '%s:%s' % (T[j][2], T[j][1]) if j >= 0 else '?'
        F[nm] += 1; P.setdefault(nm, Counter())[(v - T[j][0]) & ~31] += 1
    else: other['kernel' if cpl != 3 else 'user %05x' % (e >> 16)] += 1
    time.sleep(dt)
for nm, c in F.most_common(28): print('%5.1f%%  %-34s %s' % (100.0 * c / n, nm, ' '.join('+%x:%d' % (a, k) for a, k in P[nm].most_common(8))))
print('elsewhere:', ', '.join('%s %.1f%%' % (a, 100.0 * k / n) for a, k in other.most_common(8)))
