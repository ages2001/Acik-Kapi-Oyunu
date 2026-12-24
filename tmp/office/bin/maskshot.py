# screenshot with the key field blacked out: maskshot.py OUT.png X1 Y1 X2 Y2
import subprocess, sys
from PIL import Image, ImageDraw
import os
o = sys.argv[1]; b = [int(v) for v in sys.argv[2:6]]; t = '/dev/shm/office_shot.png'
subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/office/q.sock', 'shot', t], capture_output=True)
im = Image.open(t).convert('RGB'); im.load(); os.unlink(t); ImageDraw.Draw(im).rectangle(b, fill=(0, 0, 0)); im.save(o)
