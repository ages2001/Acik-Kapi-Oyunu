#!/usr/bin/env python3
"""play.py STEP... : the guest runs only while the steps are done, then it is paused and a picture taken
  KEYS:SECONDS   hold keys (qcodes joined by +) for that time of the guest's running; "-" = nothing
  KEYS:NNf       hold them for NN pictures of the game (counted by looking at the screen 25 times a second)
  save:NAME / load:NAME   a snapshot of the whole VM
  shot:FILE      a picture in between; at the end /tmp/games/p.png is always written
Times are wall clock; under load the game runs slower, so NF:n after a step waits for n frames of the trace instead (not used)."""
import socket, json, sys, time, os
from PIL import Image
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
def hmp(c): r = cmd('human-monitor-command', **{'command-line': c}); return r.get('return', str(r)).strip()
def key(k, down): cmd("input-send-event", events=[{"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": k}}}])
def shot(p):
    cmd("screendump", filename=p + '.ppm'); im = Image.open(p + '.ppm').convert('RGB'); im.save(p); os.unlink(p + '.ppm'); return im
import zlib
fr = [0, 0.0]
def look():
    cmd("screendump", filename='/dev/shm/games.ppm')
    with open('/dev/shm/games.ppm', 'rb') as q: return zlib.crc32(q.read())
def frames(n):
    t0 = time.time(); last = look(); k = 0
    while k < n and time.time() - t0 < 60 + n:
        time.sleep(0.03); c = look()
        if c != last: k += 1; last = c
    fr[0] += k; fr[1] += time.time() - t0
held = []
def hold(want):
    global held
    for k in held:
        if k not in want: key(k, False)
    for k in want:
        if k not in held: key(k, True)
    held = want
run = False
for a in sys.argv[1:]:
    c, _, v = a.partition(':')
    if c == 'save': cmd('stop'); print('save', v, hmp('savevm ' + v)); run = False; continue
    if c == 'load': cmd('stop'); print('load', v, hmp('loadvm ' + v)); run = False; held = []; continue
    if c == 'del': print('del', v, hmp('delvm ' + v)); continue
    if c == 'shot': shot(v); continue
    if c == 'until':                             # until:FILE:x0,y0,x1,y1:SECONDS  that part of the screen looks like in FILE
        fn, box, lim = v.split(':'); box = tuple(int(q) for q in box.split(',')); ref = Image.open(fn).convert('RGB').crop(box).tobytes(); t0 = time.time(); same = 0
        if not run: cmd('cont'); run = True
        while time.time() - t0 < float(lim):
            im = shot('/dev/shm/gm.png').crop(box).tobytes(); same = sum(a == b for a, b in zip(im, ref)) / len(ref)
            if same > 0.88: break
            time.sleep(0.15)
        cmd('stop'); run = False
        print('until %s: %.1f s, %.3f alike' % (fn, time.time() - t0, same)); continue
    want = [] if c == '-' else c.split('+')
    if not run: cmd('cont'); run = True          # (QEMU drops keys for a paused guest)
    hold(want)
    if v.endswith('f'): frames(int(v[:-1]))
    else: time.sleep(float(v))
if fr[0]: print('%d pictures in %.1f s' % tuple(fr))
if not run: cmd('cont')
hold([]); cmd('stop'); shot('/tmp/games/p.png')
