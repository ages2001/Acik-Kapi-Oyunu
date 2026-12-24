#!/usr/bin/env python3
"""hold.py KEY SECONDS | hold.py move DX DY [STEPS] : a key held down; the mouse moved by so many counts (for games that grab it)"""
import socket, json, sys, os, time
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities')
def key(k, d): return {"type": "key", "data": {"down": d, "key": {"type": "qcode", "data": k}}}
if sys.argv[1] == 'move':
    n = int(sys.argv[4]) if len(sys.argv) > 4 else 10
    for i in range(n):
        print(cmd('input-send-event', events=[{"type": "rel", "data": {"axis": "x", "value": int(sys.argv[2]) // n}}, {"type": "rel", "data": {"axis": "y", "value": int(sys.argv[3]) // n}}]) if i == 0 else cmd('input-send-event', events=[{"type": "rel", "data": {"axis": "x", "value": int(sys.argv[2]) // n}}, {"type": "rel", "data": {"axis": "y", "value": int(sys.argv[3]) // n}}]) and '', end=''); time.sleep(0.05)
else:
    print(cmd('input-send-event', events=[key(sys.argv[1], True)])); time.sleep(float(sys.argv[2])); print(cmd('input-send-event', events=[key(sys.argv[1], False)]))
