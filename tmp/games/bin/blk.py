#!/usr/bin/env python3
"""blk.py SECS: what the guest's disks read and wrote in this time"""
import socket, json, sys, time
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r['return']
def st(): return {b['device']: (b['stats']['rd_bytes'], b['stats']['wr_bytes'], b['stats']['rd_operations']) for b in cmd('query-blockstats')}
a = st(); time.sleep(float(sys.argv[1])); b = st()
for k in b: print(k, 'read %d KB in %d operations, wrote %d KB' % ((b[k][0]-a[k][0])//1024, b[k][2]-a[k][2], (b[k][1]-a[k][1])//1024))
