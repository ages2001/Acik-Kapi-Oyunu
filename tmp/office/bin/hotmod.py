#!/usr/bin/env python3
"""hotmod.py N CR3 BASE MAP : as symprof.py, by object module and address (static functions have no name in the map)"""
import sys, re, subprocess, collections, os, bisect
VM = os.environ.get('VM', '/home/claude/vm/office'); n = int(sys.argv[1]); cr3 = sys.argv[2]; base = int(sys.argv[3], 16)
Q = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
sym = []; mod = '?'
for ln in open(sys.argv[4], errors='replace'):
    m = re.match(r'^Module: \S*?([^/]+)\(', ln)
    if m: mod = m[1]; continue
    m = re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
    if m and int(m[1], 16) >= 0x401000: sym.append((int(m[1], 16) - 0x400000, m[2], mod))
sym.sort(); ad = [a for a, _, _ in sym]
C = collections.Counter(); M = collections.Counter()
for i in range(n):
    r = subprocess.run(Q + ['info registers'], capture_output=True, text=True).stdout
    m = re.search(r'EIP=([0-9a-f]{8})', r); c = re.search(r'CR3=([0-9a-f]{8})', r)
    if not m or 'HLT=1' in r or c[1] != cr3: continue
    o = int(m[1], 16) - base
    if not 0x1000 <= o < 0x180000: continue
    k = bisect.bisect_right(ad, o) - 1; C['%s %s+%x' % (sym[k][2], sym[k][1], o - sym[k][0])] += 1; M[sym[k][2]] += 1
print(dict(M))
for k, v in sorted(C.items(), key=lambda x: x[0]): print('%4d %s' % (v, k))
