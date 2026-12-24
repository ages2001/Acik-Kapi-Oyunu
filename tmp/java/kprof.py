#!/usr/bin/env python3
"""kprof.py [SAMPLES] : kernel-mode EIPs of the guest and the last page fault address"""
import socket, json, sys, time, re, os, collections
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities"); H = lambda c: cmd("human-monitor-command", **{"command-line": c})
N = int(sys.argv[1]) if len(sys.argv) > 1 else 300; k = collections.Counter(); c2 = collections.Counter(); u = 0
for i in range(N):
    t = H('info registers'); g = lambda p: int(re.search(p, t).group(1), 16)
    e = g(r'EIP=([0-9a-f]+)'); 
    if g(r'CPL=(\d)') == 0: k[e & ~0x3f] += 1; c2[g(r'CR2=([0-9a-f]+)') >> 16] += 1
    else: u += 1
    time.sleep(0.04)
print('user', u, 'of', N)
for a, n in k.most_common(22): print('%08x %d' % (a, n))
print('fault addresses:', ' '.join('%04x0000:%d' % x for x in c2.most_common(20)))
