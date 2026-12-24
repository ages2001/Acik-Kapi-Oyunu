#!/usr/bin/env python3
"""atkey.py [SECS] : 0 when the setup's key page is on the screen (waits up to SECS for it); the picture is read in memory, never kept"""
import subprocess, time, os, sys
from PIL import Image, ImageChops
ref = Image.open('/home/claude/out/office/01-o12-setup-product-key-page.png').convert('L').crop((85, 48, 275, 76)); t0 = time.time(); lim = float(sys.argv[1]) if len(sys.argv) > 1 else 0; f = '/dev/shm/atkey.png'
while True:
    subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/office/q.sock', 'shot', f], capture_output=True)
    try:
        im = Image.open(f).convert('L'); im.load()
        if im.size == (640, 480) and ImageChops.difference(im.crop((85, 48, 275, 76)), ref).point(lambda v: 255 if v > 60 else 0).histogram()[255] < 200:
            if lim: print('key page after %d s' % (time.time() - t0))
            os.unlink(f); sys.exit(0)
    except Exception: pass
    if time.time() - t0 >= lim: break
    time.sleep(2)
if os.path.exists(f): os.unlink(f)
sys.exit(1)
