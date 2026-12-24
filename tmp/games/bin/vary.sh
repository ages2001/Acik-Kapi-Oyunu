#!/bin/bash
# vary.sh SNAP "STEPS" "STEPS" ... : each variant from the snapshot, the last picture of each in one strip (play field around Mario)
S=$1; shift; i=0; L=""
for v in "$@"; do i=$((i+1)); python3 /tmp/games/bin/play.py load:$S $v >/dev/null; cp /tmp/games/p.png /tmp/games/v$i.png; L="$L /tmp/games/v$i.png"; done
python3 - $L <<'P'
import sys
from PIL import Image, ImageDraw
n = len(sys.argv) - 1; W, H = 420, 330; c = 3
s = Image.new('RGB', (W * min(n, c), H * ((n + c - 1) // c)))
for i, f in enumerate(sys.argv[1:]):
    im = Image.open(f).convert('RGB').crop((180, 120, 180 + W, 120 + H)); ImageDraw.Draw(im).rectangle((0, 0, 14, 12), fill=(255, 255, 255)); ImageDraw.Draw(im).text((3, 1), str(i + 1), fill=(0, 0, 0)); s.paste(im, (W * (i % c), H * (i // c)))
s.save('/tmp/games/s.png')
P
