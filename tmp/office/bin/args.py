#!/usr/bin/env python3
"""args.py N CR3 RETADDR COUNT : passive look at the arguments behind a return address on the stack of the process CR3"""
import sys, re, subprocess, os, time
VM = os.environ['VM']; n = int(sys.argv[1]); cr3 = sys.argv[2]; ra = int(sys.argv[3], 16); cnt = int(sys.argv[4]); Q = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
def hmp(c): return subprocess.run(Q + [c], capture_output=True, text=True).stdout
t0 = time.time(); last = None
for i in range(n):
    r = hmp('info registers'); c = re.search(r'CR3=([0-9a-f]{8})', r)[1]
    if c != cr3 or int(re.search(r'EIP=([0-9a-f]{8})', r)[1], 16) >= 0x80000000: continue
    sp = re.search(r'ESP=([0-9a-f]{8})', r)[1]
    w = [int(v, 16) for ln in hmp('x /400xw 0x' + sp).splitlines() if ':' in ln for v in re.findall(r'0x([0-9a-f]{8})', ln.split(':', 1)[1])]
    for k, v in enumerate(w):
        if v == ra:
            a = w[k + 1:k + 1 + cnt]
            s = ' '.join('%x' % x if x > 0xffff else str(x) for x in a)
            if s != last: print('%6.2f %s' % (time.time() - t0, s)); last = s
            break
