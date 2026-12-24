#!/usr/bin/env python3
"""frames.py SECONDS [GAP] : when does the picture on the guest's screen change?"""
import subprocess, sys, time, os
from PIL import Image, ImageChops
VM = os.environ['VM']; V = '/home/claude/sr/vm.py'
end = time.time() + float(sys.argv[1]); gap = float(sys.argv[2]) if len(sys.argv) > 2 else 2.0
last = None; tl = None; n = 0
while time.time() < end:
    subprocess.run(['python3', V, 'shot', '/tmp/java/fr.png'], capture_output=True)
    im = Image.open('/tmp/java/fr.png').convert('RGB')
    if last is not None and im.size == last.size:
        b = ImageChops.difference(im, last).getbbox()
        if b:
            t = time.time(); print('%s changed %s%s' % (time.strftime('%H:%M:%S'), b, ' after %.1f s' % (t - tl) if tl else '')); tl = t; n += 1; sys.stdout.flush()
    last = im; time.sleep(gap)
print(n, 'changes')
