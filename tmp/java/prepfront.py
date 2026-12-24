#!/usr/bin/env python3
"""prepfront.py SECONDS : as long as it runs, a "Preparing ..." window of REXLDR that lies behind is clicked to the front (needed only for a REXCORE before b6e2d046)"""
import subprocess, sys, time
from PIL import Image
V = '/home/claude/sr/vm.py'; end = time.time() + float(sys.argv[1]); n = 0; last = ''
while time.time() < end:
    subprocess.run(['python3', V, 'shot', '/tmp/java/pf.png'], capture_output=True)
    im = Image.open('/tmp/java/pf.png').convert('RGB')
    if im.size == (640, 480):
        w = im.crop((200, 262, 440, 296)).getcolors(10); t = im.getpixel((200, 181))
        if w and len(w) == 1 and w[0][1] == (255, 255, 255) and t == (192, 199, 200):
            subprocess.run(['python3', V, 'q', 'rclick', '319', '187'], capture_output=True); n += 1; print(time.strftime('%H:%M:%S'), 'to the front'); sys.stdout.flush()
    time.sleep(6)
print(n, 'times')
