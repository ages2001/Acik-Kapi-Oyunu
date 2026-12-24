#!/usr/bin/env python3
"""z2.py IN.png OUT.png [x0 y0 x1 y1]: twice the size, sharp"""
import sys
from PIL import Image
a = Image.open(sys.argv[1]).convert('RGB')
if len(sys.argv) > 3: a = a.crop(tuple(int(v) for v in sys.argv[3:7]))
a.resize((a.width * 2, a.height * 2), Image.NEAREST).save(sys.argv[2])
