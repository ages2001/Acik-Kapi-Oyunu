#!/usr/bin/env python3
"""symprof.py N CR3 BASE MAP : N samples of the guest, the addresses of the process CR3 inside one module (at BASE, Open Watcom MAP) by function"""
import sys, re, subprocess, collections, os, bisect
VM = os.environ.get('VM', '/home/claude/vm/office'); n = int(sys.argv[1]); cr3 = sys.argv[2]; base = int(sys.argv[3], 16)
Q = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
sym = []
for ln in open(sys.argv[4], errors='replace'):
    m = re.match(r'^([0-9a-f]{4}):([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
    if m and m[1] == '0001': sym.append((int(m[2], 16), m[3]))
    m = re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
    if m and int(m[1], 16) >= 0x401000: sym.append((int(m[1], 16) - 0x401000, m[2]))
sym = sorted(set(sym)); ad = [a for a, _ in sym]
C = collections.Counter(); T = collections.Counter()
for i in range(n):
    r = subprocess.run(Q + ['info registers'], capture_output=True, text=True).stdout
    m = re.search(r'EIP=([0-9a-f]{8})', r); c = re.search(r'CR3=([0-9a-f]{8})', r)
    if not m: continue
    e = int(m[1], 16)
    if 'HLT=1' in r: T['idle'] += 1; continue
    if e >= 0x80000000: T['kernel'] += 1; continue
    if c[1] != cr3: T['other process ' + c[1]] += 1; continue
    o = e - base - 0x1000
    if 0 <= o < 0x180000:
        k = bisect.bisect_right(ad, o) - 1; C[sym[k][1] + '+%x' % (o - sym[k][0])[:0] if False else sym[k][1]] += 1; T['module'] += 1
    else: T['process, %08x' % (e & 0xFFFF0000)] += 1
print(dict(T.most_common(12)))
for k, v in C.most_common(30): print('%4d %s' % (v, k))
