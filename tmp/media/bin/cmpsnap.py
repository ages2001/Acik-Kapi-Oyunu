#!/usr/bin/env python3
"""cmpsnap.py FILM MS PICTURE.BMP [out.png] : the picture DirectShow gave at a time, against the host's ffmpeg"""
import sys, subprocess, numpy as np
from PIL import Image
film, ms, bmp = sys.argv[1], int(sys.argv[2]), sys.argv[3]
im = Image.open(bmp).convert("RGB"); a = np.asarray(im).astype(int); h, w = a.shape[:2]
raw = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-i", film, "-vf", "scale=%d:%d" % (w, h), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True).stdout
n = len(raw) // (w * h * 3); f = np.frombuffer(raw[:n * w * h * 3], np.uint8).reshape(n, h, w, 3).astype(int)
def psnr(x, y):
    e = ((x - y) ** 2).mean(); return 99.0 if e == 0 else 10 * np.log10(255 * 255 / e)
p = [psnr(a, f[i]) for i in range(n)]; best = int(np.argmax(p)); want = ms * n // (n * 40)
print("%s: %dx%d, %d frames; at %d ms frame %d expected (PSNR %.1f), best match frame %d (PSNR %.1f)" % (bmp, w, h, n, ms, want, p[min(want, n - 1)], best, p[best]))
if len(sys.argv) > 4: Image.fromarray(np.concatenate([a, f[best]], 1).astype(np.uint8)).save(sys.argv[4])
