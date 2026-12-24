#!/usr/bin/env python3
"""tick.py [SECS] : waits until the key page shows its green tick (0), at most SECS; picture in memory only"""
import subprocess, os, sys, time
from PIL import Image
t0 = time.time(); lim = float(sys.argv[1]) if len(sys.argv) > 1 else 0; f = '/dev/shm/tk.png'
while True:
    subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/office/q.sock', 'shot', f], capture_output=True)
    try:
        im = Image.open(f).convert('RGB'); im.load(); os.unlink(f)
        g = r = 0
        for x in range(384, 410):
            for y in range(220, 244):
                p = im.getpixel((x, y)); g += p[1] > 180 and p[0] < 100; r += p[0] > 180 and p[1] < 100
        if g > 10: print('green tick after %d s' % (time.time() - t0)); sys.exit(0)
        if r > 10: print('red cross after %d s' % (time.time() - t0)); sys.exit(2)
    except Exception: pass
    if time.time() - t0 >= lim: break
    time.sleep(2)
print('no mark'); sys.exit(1)
