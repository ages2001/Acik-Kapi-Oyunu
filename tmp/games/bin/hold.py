#!/usr/bin/env python3
"""hold.py K1[+K2] SECONDS ...: hold keys of my VM (QKeyCode names) for some time; "wait" SECONDS pauses, "shot" FILE takes a picture"""
import socket, json, sys, time, os
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
def key(ks, down):
    return cmd("input-send-event", events=[{"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": k}}} for k in ks])
a = sys.argv[1:]
for i in range(0, len(a), 2):
    if a[i] == 'wait': time.sleep(float(a[i+1])); continue
    if a[i] == 'shot':
        cmd("screendump", filename=a[i+1] + '.ppm')
        from PIL import Image
        Image.open(a[i+1] + '.ppm').save(a[i+1]); os.unlink(a[i+1] + '.ppm'); continue
    ks = a[i].split('+'); r = key(ks, True)
    if 'error' in r: print(r)
    time.sleep(float(a[i+1])); key(ks, False); time.sleep(0.1)
