#!/usr/bin/env python3
"""mini.py FILES... : the play fields at half size (averaged, which also undoes the dithering), 3 in a row -> /tmp/games/s.png; TIME shown from the last"""
import sys
from PIL import Image, ImageDraw
F = sys.argv[1:]; n = len(F); c = 2 if n <= 4 else 3; W, H = 318, 180
s = Image.new('RGB', (W * min(c, n), H * ((n + c - 1) // c) + 0))
for i, f in enumerate(F):
    im = Image.open(f).convert('RGB').crop((2, 40, 638, 470)).resize((W, 215), Image.BOX)
    p = im.crop((0, 35, W, 215)); p.paste(im.crop((250, 2, 290, 20)), (278, 0)); s.paste(p, (W * (i % c), H * (i // c)))
    ImageDraw.Draw(s).rectangle((W * (i % c), H * (i // c), W * (i % c) + W - 1, H * (i // c) + H - 1), outline=(255, 0, 255))
s.save('/tmp/games/s.png')
