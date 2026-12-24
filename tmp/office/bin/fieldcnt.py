#!/usr/bin/env python3
"""fieldcnt.py : how many letter groups stand in the setup's key field (columns with ink); the picture is read in memory and never shown or kept"""
import subprocess, os
from PIL import Image
f = '/dev/shm/fc.png'
subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/office/q.sock', 'shot', f], capture_output=True)
im = Image.open(f).convert('L'); im.load(); os.unlink(f)
b = im.crop((88, 224, 376, 240)); w, h = b.size
ink = [any(b.getpixel((x, y)) < 100 for y in range(h)) for x in range(w)]
runs = sum(1 for x in range(w) if ink[x] and (x == 0 or not ink[x - 1]))
print('ink runs', runs, 'first/last ink column', next((x for x in range(w) if ink[x]), None), next((x for x in range(w - 1, -1, -1) if ink[x]), None), 'mean grey', sum(b.getdata()) // (w * h))
