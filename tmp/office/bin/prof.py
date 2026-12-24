#!/usr/bin/env python3
"""prof.py [N] : N samples of the running guest's EIP, grouped by module (PE images found from the address downwards in RAM of the current process)"""
import subprocess, re, sys, collections, os, time
VM = os.environ.get('VM', '/home/claude/vm/office'); n = int(sys.argv[1]) if len(sys.argv) > 1 else 60; Q = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
def hmp(c): return subprocess.run(Q + [c], capture_output=True, text=True).stdout
C = collections.Counter(); A = collections.defaultdict(collections.Counter)
for i in range(n):
    r = hmp('info registers'); m = re.search(r'EIP=([0-9a-f]{8})', r); c = re.search(r'CR3=([0-9a-f]{8})', r)
    if not m: continue
    e = int(m[1], 16); h = 'HLT=1' in r; k = 'idle' if h else 'kernel' if e >= 0x80000000 else c[1] + ' %08x' % (e & 0xFFFF0000); C[k] += 1; A[k][e] += 1
for k, v in C.most_common(18): print('%4d  %s   %s' % (v, k, ' '.join('%08x:%d' % x for x in A[k].most_common(4))))
