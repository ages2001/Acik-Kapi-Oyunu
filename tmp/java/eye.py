#!/usr/bin/env python3
"""eye.py IN.png OUT.png : a dithered picture as the eye mixes it (4x4 mean) - to judge colours; the screen itself has the pattern"""
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB'); w, h = im.size
im.resize((w // 4, h // 4), Image.BOX).resize((w, h), Image.BICUBIC).save(sys.argv[2])
