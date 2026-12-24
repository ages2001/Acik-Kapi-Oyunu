#!/usr/bin/env python3
"""page.py licence|choose|progress|error [SECS] : waits until that page of Office's setup is on the screen (its title compared with a picture of it)
error: the setup's closing page or the error reporter; the picture is read in memory only"""
import subprocess, sys, time, os
from PIL import Image, ImageChops
R = {'licence': ('/tmp/office/ref/licence.png', (85, 48, 440, 76)), 'choose': ('/tmp/office/ref/choose.png', (85, 48, 350, 76)), 'progress': ('/tmp/office/ref/progress.png', (100, 48, 270, 76))}
n = sys.argv[1]; lim = float(sys.argv[2]) if len(sys.argv) > 2 else 0; f = '/dev/shm/pg.png'; ref, box = R[n]; ref = Image.open(ref).convert('L').crop(box); t0 = time.time()
while True:
    subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/office/q.sock', 'shot', f], capture_output=True)
    try:
        im = Image.open(f).convert('L'); im.load(); os.unlink(f)
        if im.size == (640, 480) and ImageChops.difference(im.crop(box), ref).point(lambda v: 255 if v > 60 else 0).histogram()[255] < 200:
            print(n, 'page after %d s' % (time.time() - t0)); sys.exit(0)
    except Exception: pass
    if time.time() - t0 >= lim: break
    time.sleep(2)
print('no', n, 'page'); sys.exit(1)
