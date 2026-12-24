#!/usr/bin/env python3
"""glpic.py A B OUT.png SCENE... : Mesa | REX | difference for the scenes"""
import sys, numpy as np
from PIL import Image
W, H = 160, 120; S = W * H * 9; a = np.memmap(sys.argv[1], np.uint8, 'r'); b = np.memmap(sys.argv[2], np.uint8, 'r'); L = [int(v) for v in sys.argv[4:]]; c = 2; r = (len(L) + c - 1) // c
o = Image.new('RGB', (c * (3 * W + 16) * 1, r * (H + 6)), (255, 0, 255))
for n, k in enumerate(L):
    x = np.array(a[k * S:k * S + W * H * 4]).reshape(H, W, 4)[::-1, :, :3]; y = np.array(b[k * S:k * S + W * H * 4]).reshape(H, W, 4)[::-1, :, :3]; d = np.clip(np.abs(x.astype(int) - y.astype(int)) * 3, 0, 255).astype(np.uint8)
    for i, m in enumerate((x, y, d)): o.paste(Image.fromarray(m), ((n % c) * (3 * W + 16) + i * (W + 2), (n // c) * (H + 6)))
o.save(sys.argv[3])
