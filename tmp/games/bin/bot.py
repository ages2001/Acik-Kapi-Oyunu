#!/usr/bin/env python3
"""bot.py SNAP [SECONDS]: plays the level on by trial from a snapshot (keyboard only, the program and its memory are only read).
A random piece of play (30-90 steps of the game's loop counter); kept when Mario is alive, further right and survives a look ahead;
then it is the new snapshot. Never more than two snapshots exist. Log: /tmp/games/ovl/bot.log, a small picture of every kept state."""
import sys, time, random, os, subprocess
sys.path.insert(0, '/tmp/games/bin')
from gm import G
from PIL import Image
g = G(); MX = 0x03cfbcf4; base = sys.argv[1]; end = time.time() + float(sys.argv[2] if len(sys.argv) > 2 else 1500)
log = open('/tmp/games/ovl/bot.log', 'a')
def say(*a): print(*a, file=log); log.flush()
held = set()
def keys(want):
    global held
    w = set() if want == '-' else set(want.split('+'))
    ev = [{"type": "key", "data": {"down": k in w, "key": {"type": "qcode", "data": k}}} for k in (held ^ w)]
    if ev: g.cmd("input-send-event", events=ev)
    held = w
def mario():
    r = g.rd(MX, 10); return r[0], r[1], r[8] - r[6]            # x, y, height of his picture
def run(seq, watch=None):
    """steps of (keys, loops); returns the x positions seen"""
    xs = []
    for k, n in seq:
        keys(k); t = g.loops() + n; t0 = time.time()
        while time.time() - t0 < 30:
            l = g.loops()
            if l >= t: break
            time.sleep(0.004)
        xs.append(mario())
    return xs
def load(n): global held; g.cmd('stop'); g.hmp('loadvm ' + n); held = set(); keys('-'); g.cmd('cont')
def R(a, b): return random.randint(a, b)
def piece():
    c = random.random()
    if c < 0.22: return [('x+right', R(12, 40))]
    if c < 0.45: return [('x+z+right', R(3, 9)), ('x+right', R(12, 26))]
    if c < 0.75: return [('x+z+right', R(12, 30)), ('x+right', R(6, 30))]
    if c < 0.84: return [('-', R(8, 50)), ('x+right', R(6, 16))]
    if c < 0.90: return [('right', R(10, 30))]
    if c < 0.95: return [('left', R(4, 14)), ('x+z+right', R(8, 24)), ('x+right', R(6, 20))]
    return [('z', R(6, 20)), ('x+right', R(10, 24))]
def alive():
    """does he still answer to the keys? (a lost life: the scene stands still)"""
    a = run([('x+right', 3), ('x+right', 4)])
    if a[-1][0] != a[0][0]: return True
    b = run([('left', 4), ('left', 5)]); return b[-1][0] != a[-1][0] or b[-1][0] != b[0][0]      # (at a wall he can still go back)
k = 0; seq0 = None; fails = 0
load(base); s0 = mario(); say(time.strftime('%H:%M:%S'), 'start', base, s0)
while time.time() < end and fails < 70 and not os.path.exists('/tmp/games/ovl/bot.stop'):
    load(base); s0 = mario(); seq = piece() + (piece() if random.random() < 0.6 else []); r = run(seq); e = r[-1]; fails += 1
    ok = e[0] - s0[0] > (25 if fails > 8 else 60) and e[0] - s0[0] < 1500 and alive()
    if not ok: say('  -', seq, s0, e); continue
    if s0[2] > 45 and e[2] < 45 and fails < 14: say('  small', seq, e); continue      # he was hit: only when nothing better comes
    g.cmd('stop'); n = 'k%d' % (int(time.time()) % 100000); m = g.hmp('savevm ' + n); e = mario(); good = None
    for la in (None, [('x+z+right', 24), ('x+right', 14)], [('x+right', 34)], [('-', 40)], [('left', 10), ('-', 24)]):   # look ahead
        if la is None: continue
        load(n); q = run(la)
        if q[-1][0] - e[0] < 1500 and alive(): good = la; break
    if not good: g.cmd('stop'); g.hmp('delvm ' + n); say('  dead end', seq, e); continue
    g.cmd('stop'); g.hmp('delvm ' + base); base = n; k += 1; load(n); g.cmd('stop')
    g.cmd('screendump', filename='/dev/shm/bot.ppm'); Image.open('/dev/shm/bot.ppm').convert('RGB').crop((2, 40, 638, 470)).resize((318, 215), Image.BOX).save('/tmp/games/ovl/bot_%03d.png' % k)
    say(time.strftime('%H:%M:%S'), 'kept %d' % k, n, e, 'after', fails, 'tries', seq); fails = 0
g.cmd('stop'); say('stopped at', base); print('last snapshot', base)
