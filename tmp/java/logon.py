#!/usr/bin/env python3
"""logon.py : waits for the logon screen, logs on, waits until Program Manager's title is there (whatever groups are open)"""
import subprocess, time, os
from PIL import Image, ImageChops
V = '/home/claude/sr/vm.py'; REF = '/home/claude/sr/ref'
def shot():
    subprocess.run(['python3', V, 'shot', '/tmp/java/lg.png'], capture_output=True)
    try: return Image.open('/tmp/java/lg.png').convert('RGB')
    except Exception: return None
def near(im, ref, box):
    r = Image.open(REF + '/' + ref).convert('RGB').crop(box)
    if im is None or im.size != (640, 480): return False
    h = ImageChops.difference(im.crop(box), r).convert('L').histogram(); return sum(h[40:]) / (r.size[0] * r.size[1]) < 0.03
t = time.time()
while time.time() - t < 500 and not near(shot(), 'logon31.png', (150, 150, 490, 330)): time.sleep(1.5)
print('logon screen after %.0f s' % (time.time() - t))
subprocess.run(['python3', V, 'q', 'key', 'ctrl-alt-delete', 'wait', '5', 'type', 'rex', 'wait', '1', 'key', 'ret'], capture_output=True)
t = time.time()
while time.time() - t < 200 and not near(shot(), 'desk31.png', (345, 243, 600, 280)): time.sleep(1.5)
print('desktop after %.0f s' % (time.time() - t)); time.sleep(6)
