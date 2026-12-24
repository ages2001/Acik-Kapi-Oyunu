#!/usr/bin/env python3
"""bot2.py SNAP SECONDS [big]: plays the level on by trial from a snapshot; two snapshots: the newest state and the one before it.
A piece of play that ends alive and further right becomes the newest; when nothing works from the newest it was a dead end and the
search goes back to the one before.  "big": first get something out of the changing block at the level's start and take it."""
import sys, time, random, os
sys.path.insert(0, '/tmp/games/bin')
from gm import G
from PIL import Image
g = G(); MX = 0x0c9072e4; end = time.time() + float(sys.argv[2]); STOP = '/tmp/games/ovl/bot.stop'
log = open('/tmp/games/ovl/bot.log', 'a')
def say(*a): print(time.strftime('%H:%M:%S'), *a, file=log); log.flush()
held = set()
def keys(want):
    global held
    w = set() if want == '-' else set(want.split('+'))
    ev = [{"type": "key", "data": {"down": k in w, "key": {"type": "qcode", "data": k}}} for k in (held ^ w)]
    if ev: g.cmd("input-send-event", events=ev)
    held = w
def mario(): return g.cam(), 0, 59                                 # the camera follows him; his own object moves in memory whenever he grows or shrinks
def run(seq):
    for k, n in seq:
        keys(k); t = g.loops() + n; t0 = time.time()
        while time.time() - t0 < 60:
            if g.loops() >= t: break
            time.sleep(0.004)
    return mario()
def load(n):                                                         # the guest still believes in the keys that were down when it was saved
    global held
    g.cmd('stop'); g.hmp('loadvm ' + n); g.cmd('cont'); held = {'x', 'z', 'right', 'left'}; keys('-')
def R(a, b): return random.randint(a, b)
def walk(x):                                                         # to that place, and stand there
    run([('-', 30)])
    for t in range(60):
        d = x - mario()[0]
        if abs(d) <= 5:
            if abs(x - run([('-', 8)])[0]) <= 7: return
            continue
        run([('right' if d > 0 else 'left', 2 + min(abs(d) // 12, 14)), ('-', 5)])
def piece():
    c = random.random()
    if c < 0.20: return [('x+right', R(12, 36))]
    if c < 0.42: return [('x+z+right', R(3, 10)), ('x+right', R(10, 26))]
    if c < 0.72: return [('x+z+right', R(14, 32)), ('x+right', R(4, 30))]
    if c < 0.80: return [('-', R(8, 60)), ('x+right', R(4, 14))]
    if c < 0.86: return [('left', R(6, 24)), ('-', R(4, 40)), ('x+right', R(6, 20))]
    if c < 0.91: return [('right', R(8, 26))]
    if c < 0.96: return [('left', R(4, 14)), ('x+z+right', R(8, 28)), ('x+right', R(6, 20))]
    return [('z', R(6, 24)), ('x+right', R(6, 20))]
def alive():
    a = run([('x+right', 3)]); b = run([('x+right', 4)])
    if b[0] != a[0]: return True
    c = run([('left', 4)]); d = run([('left', 5)]); return d[0] != b[0]
num = 0
def picture(t):
    global num
    num += 1; g.cmd('screendump', filename='/dev/shm/bot.ppm'); Image.open('/dev/shm/bot.ppm').convert('RGB').crop((2, 40, 638, 470)).resize((318, 215), Image.BOX).save('/tmp/games/ovl/b2_%03d.png' % num); say('  picture %d: %s' % (num, t))
def name(): return 'n%d' % (int(time.time()) % 1000000)
cur = sys.argv[1]; old = None; ok_old = False
if len(sys.argv) > 3:                                                # the block hangs at x 380 of the level
    while time.time() < end and not os.path.exists(STOP):
        load(cur); w = R(0, 70); walk(368); run([('-', 1 + w), ('z', 16), ('-', 44)]); m = mario()
        s = random.choice(([('right', R(10, 16)), ('z', 15), ('z+left', R(14, 20)), ('left', R(4, 14)), ('-', 20), ('right', R(4, 12)), ('-', 20)], [('left', R(12, 20)), ('z', 12), ('z+right', R(14, 20)), ('-', 20), ('left', R(3, 9)), ('-', 20)], [('x+right', R(20, 40)), ('left', 20), ('-', 20)]))
        e = run(s)
        if e[2] > 45: g.cmd('stop'); n = name(); g.hmp('savevm ' + n); say('big', n, e, 'wait', w, s); g.hmp('delvm ' + cur); cur = n; picture(str(e)); break
        say('  not big', m, e, 'wait', w)
fails = 0; n0 = 0
while time.time() < end and not os.path.exists(STOP):
    load(cur); s0 = mario(); seq = piece() + (piece() if random.random() < 0.35 else []); e = run(seq); fails += 1; dx = e[0] - s0[0]
    if 40 < dx < 1500 and alive():
        g.cmd('stop'); m = mario()
        if old: g.hmp('delvm ' + old)
        old = cur; cur = name(); g.hmp('savevm ' + cur); say('kept', cur, m, 'after', fails, seq); picture(str(m)); fails = 0; continue
    say('  -', s0, e, seq)
    if fails >= (22 if old else 90):
        if not old: say('nothing works from', cur); break
        say('dead end', cur, '- back to', old); g.cmd('stop'); g.hmp('delvm ' + cur); cur, old, fails = old, None, 0
g.cmd('stop'); say('stopped at', cur, 'before it', old)
