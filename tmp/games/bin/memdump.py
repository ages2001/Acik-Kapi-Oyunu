#!/usr/bin/env python3
"""memdump.py SNAP|- "STEPS"... : after each group of play steps the guest's RAM goes to /tmp/games/ovl/mN.bin (and a picture mN.png)"""
import subprocess, sys, os
sys.argv, A = [sys.argv[0]], sys.argv[1:]
import socket, json
def hmp(c):
    s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw'); f.readline()
    def cmd(ex, **a):
        f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); f.flush()
        while True:
            r = json.loads(f.readline())
            if 'return' in r or 'error' in r: return r
    cmd('qmp_capabilities'); r = cmd('human-monitor-command', **{'command-line': c}); s.close(); return r.get('return', '')
if A[0] != '-': print(hmp('stop'), hmp('loadvm ' + A[0]))
for i, g in enumerate(A[1:]):
    if g: subprocess.run(['python3', '/tmp/games/bin/play.py'] + g.split(), stdout=subprocess.DEVNULL)
    hmp('stop'); hmp('pmemsave 0 %d "/tmp/games/ovl/m%d.bin"' % (384 << 20, i)); hmp('screendump /tmp/games/ovl/m%d.ppm' % i)
print([os.path.getsize('/tmp/games/ovl/m%d.bin' % i) >> 20 for i in range(len(A) - 1)])
