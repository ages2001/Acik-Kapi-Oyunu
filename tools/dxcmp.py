#!/usr/bin/env python3
"""dxcmp.py - compare two folders of pictures D9TEST.EXE (or another picture test) saved

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/dxcmp.py DIR_A DIR_B [SHEET.png] [PATTERN]

Prints for each picture the share of pixels that differ by more than 24 of 255
in any channel, and the mean difference; writes a sheet with A, B and the
difference (times 4) side by side.  A is the reference (Wine, or real DirectX).
"""
import fnmatch
import os
import sys

from PIL import Image, ImageChops, ImageDraw


def main():
    a, b = sys.argv[1], sys.argv[2]
    sheet = sys.argv[3] if len(sys.argv) > 3 else None
    pat = sys.argv[4] if len(sys.argv) > 4 else "*.BMP"
    names = sorted(n for n in os.listdir(a) if fnmatch.fnmatch(n.upper(), pat.upper()))
    rows = []
    for n in names:
        q = [m for m in os.listdir(b) if m.upper() == n.upper()]
        if not q:
            print("%-12s missing in %s" % (n, b))
            continue
        x, y = Image.open(os.path.join(a, n)).convert("RGB"), Image.open(os.path.join(b, q[0])).convert("RGB")
        if x.size != y.size:
            print("%-12s sizes %s %s" % (n, x.size, y.size))
            continue
        d = ImageChops.difference(x, y)
        m = d.split()
        worst = ImageChops.lighter(ImageChops.lighter(m[0], m[1]), m[2])
        h = worst.histogram()
        px = x.size[0] * x.size[1]
        print("%-12s %6.2f %% of the pixels off by more than 24, mean %.2f, worst %d" % (
            n, 100.0 * sum(h[25:]) / px, sum(i * c for i, c in enumerate(h)) / px, max(i for i, c in enumerate(h) if c)))
        rows.append((n, x, y, d.point(lambda v: min(255, v * 4))))
    if sheet and rows:
        w, h = rows[0][1].size
        out = Image.new("RGB", (w * 3 + 8, (h + 4) * len(rows)), (128, 128, 128))
        dr = ImageDraw.Draw(out)
        for i, (n, x, y, d) in enumerate(rows):
            for k, im in enumerate((x, y, d)):
                out.paste(im, (k * (w + 4), i * (h + 4)))
            dr.text((4, i * (h + 4) + 2), n, fill=(255, 255, 0))
        out.save(sheet)


if __name__ == "__main__":
    main()
