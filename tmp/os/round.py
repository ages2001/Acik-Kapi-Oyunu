#!/usr/bin/env python3
"""round.py NAME:LETTER[:MAX[:CLOSEKEYS]] ... - starts C:\\LETTER.BAT for each, waits for a still picture, keeps /tmp/os/rd/NAME*.png, closes the program again"""
import sys, time, subprocess, os
from PIL import Image, ImageChops
V = ['python3', '/home/claude/out/os/osvm.py']; D = '/tmp/os/rd'; os.makedirs(D, exist_ok=True)
src = open('/tmp/os/go.sh').read(); i = src.index('T=[Image'); j = src.index('base=Image.open('); exec(src[i:j])
def run(*a): return subprocess.run(V + list(a), capture_output=True, text=True).stdout.strip()
def shot(f='/tmp/os/_rd.png'):
    run('shot', f)
    try: im = Image.open(f).convert('RGB'); im.load(); return im
    except Exception: return None
def diff(a, b):
    if a is None or b is None or a.size != b.size: return 1.0
    a = a.crop((0, 0, a.size[0], a.size[1] - 28)); b = b.crop((0, 0, b.size[0], b.size[1] - 28))
    return ImageChops.difference(a, b).convert('L').point(lambda x: 255 if x > 24 else 0).histogram()[255] / float(a.size[0] * a.size[1])
def ops():
    r = subprocess.run(['python3', '/tmp/os/iost.py', '1'], capture_output=True, text=True).stdout
    try: return int(r.split(' reads')[0].split()[-1]) + int(r.split(' writes')[0].split()[-1])
    except Exception: return -1
def log(*a):
    s = time.strftime('%H:%M:%S ') + ' '.join(map(str, a)); print(s, flush=True); open(D + '/log.txt', 'a').write(s + '\n')
def typed(cmd):
    """Start > Run, with the text typed slowly and looked at"""
    for n in range(4):
        a = shot(); run('q', 'key', 'ctrl-esc'); time.sleep(2.5); b = shot()
        if diff(a, b) < 0.01: run('q', 'key', 'esc'); time.sleep(2); continue
        run('q', 'key', 'r')
        for k in range(12):
            time.sleep(1.5); c = shot()
            if diff(b, c) > 0.02 and diff(a, c) > 0.02: break
        else: run('q', 'key', 'esc', 'key', 'esc'); time.sleep(2); continue
        time.sleep(1.5); args = []
        for ch in cmd: args += ['type', ch, 'wait', '0.22']
        run('q', *args); time.sleep(1.5); run('q', 'key', 'ret'); return True
    return False
def one(name, letter, mx, close):
    base = shot(); t0 = time.time()
    if base is None or base.size != (640, 480): log(name, 'the screen is', base.size if base else None); return False
    if not typed('c:\\%s.bat' % letter.lower()): log(name, 'NOT STARTED: no Run dialog'); return True
    last = None; same = 0; idle = 0; seen = []; st = 'time is up'
    while time.time() - t0 < mx:
        time.sleep(7); im = shot()
        if im is None: st = 'no picture'; break
        if im.size[0] == 720: st = 'TEXT MODE'; im.save('%s/%s-text.png' % (D, name)); return False
        d = diff(im, base); p = prep(im)
        same = same + 1 if last is not None and diff(im, last) < 0.0008 and d > 0.004 and not p else 0
        if d > 0.004 and not p and (not seen or diff(im, seen[-1]) > 0.01): seen.append(im); im.save('%s/%s-%d.png' % (D, name, len(seen)))
        idle = idle + 1 if d <= 0.004 and ops() == 0 else 0
        last = im
        if idle >= 7: st = 'nothing but the desktop, the disk idle'; break
        if same >= 4 and ops() < 60: st = 'still'; break
    if last is not None: last.save('%s/%s.png' % (D, name))
    log('%-10s %4.0f s, %d pictures, differs %.3f: %s' % (name, time.time() - t0, len(seen), diff(last, base), st))
    for k in close.split('+') if close else ['alt-f4', 'alt-f4', 'ret', 'alt-f4', 'esc']:
        im = shot()
        if diff(im, base) <= 0.004: break
        if k == '-': return True
        run('q', 'key', k); time.sleep(6)
    im = shot()
    if diff(im, base) > 0.004: im.save('%s/%s-LEFT.png' % (D, name)); log(name, 'did not close, differs %.3f' % diff(im, base))
    return True
for a in sys.argv[1:]:
    p = a.split(':'); 
    if not one(p[0], p[1], int(p[2]) if len(p) > 2 and p[2] else 420, p[3] if len(p) > 3 else ''): break
log('round done')
