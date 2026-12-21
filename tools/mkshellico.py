#!/usr/bin/env python3
"""mkshellico.py - the shell icons REXSHIM carries for Windows NT 3.x

by ages2001

    python3 tools/mkshellico.py [OUT_DIR]      (default: res/)

NT 3.x's SHELL32 holds no folder, drive or document icons.  REXSHIM draws
them for SHGetFileInfo(SHGFI_ICON); programs that ask for the icon's
location (SHGFI_ICONLOCATION) and then call ExtractIcon - Inno Setup's
folder pages - need a file that holds them.  These go into REXSHIM.DLL's
resources (res/rexshim.rc), in this order (ExtractIcon index):

    0 RXFOLDER  closed folder     1 RXFOPEN  open folder
    2 RXDOC     document          3 RXEXE    program
    4 RXDRIVE   drive
    5 RXCHEVDN  "show more" arrow    6 RXCHEVUP  "show less" arrow
                (COMDLG32's icons 577 / 578 of Windows 8 and later, which
                programs load for their own expanders - Rufus; shimapi41.c)

16-colour 32 and 16 px images only: ExtractIcon of NT 3.x cannot read
32-bit ones (tools/icowrite.py).  Drawn here, pixel by pixel - no artwork of
anyone else's.
"""
import os
import sys

from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from icowrite import write_ico  # noqa: E402

K = (0, 0, 0, 255)
Y = (255, 255, 0, 255)
DY = (128, 128, 0, 255)
W = (255, 255, 255, 255)
G = (192, 192, 192, 255)
DG = (128, 128, 128, 255)
B = (0, 0, 128, 255)
GR = (0, 255, 0, 255)


def canvas(s):
    return Image.new("RGBA", (s, s), (0, 0, 0, 0))


def folder(s, opened=False):
    im = canvas(s); d = ImageDraw.Draw(im); u = s / 16.0
    def r(x0, y0, x1, y1, fill, outline=K):
        d.rectangle([round(x0 * u), round(y0 * u), round(x1 * u) - 1, round(y1 * u) - 1], fill=fill, outline=outline)
    r(1, 3, 7, 5, Y)                       # tab
    r(1, 4, 15, 14, DY if opened else Y)   # body
    if opened:
        pts = [(round(3 * u), round(7 * u)), (round(16 * u) - 1, round(7 * u)),
               (round(13 * u), round(14 * u) - 1), (round(1 * u), round(14 * u) - 1)]
        d.polygon(pts, fill=Y, outline=K)
    else:
        d.line([(round(2 * u), round(6 * u)), (round(14 * u) - 1, round(6 * u))], fill=W)
    return im


def document(s):
    im = canvas(s); d = ImageDraw.Draw(im); u = s / 16.0
    x0, y0, x1, y1 = round(3 * u), round(1 * u), round(13 * u) - 1, round(15 * u) - 1
    f = round(3 * u)
    d.polygon([(x0, y0), (x1 - f, y0), (x1, y0 + f), (x1, y1), (x0, y1)], fill=W, outline=K)
    d.line([(x1 - f, y0), (x1 - f, y0 + f), (x1, y0 + f)], fill=K)
    for k in range(5, 14, 2):
        d.line([(round(5 * u), round(k * u)), (round(11 * u), round(k * u))], fill=DG)
    return im


def program(s):
    im = canvas(s); d = ImageDraw.Draw(im); u = s / 16.0
    d.rectangle([round(1 * u), round(2 * u), round(15 * u) - 1, round(14 * u) - 1], fill=W, outline=K)
    d.rectangle([round(1 * u), round(2 * u), round(15 * u) - 1, round(4 * u)], fill=B, outline=K)
    return im


def drive(s):
    im = canvas(s); d = ImageDraw.Draw(im); u = s / 16.0
    d.rectangle([round(1 * u), round(5 * u), round(15 * u) - 1, round(12 * u) - 1], fill=G, outline=K)
    d.line([(round(2 * u), round(10 * u)), (round(14 * u) - 1, round(10 * u))], fill=DG)
    d.rectangle([round(11 * u), round(7 * u), round(13 * u), round(8 * u)], fill=GR)
    return im


def chevron(s, up, scale=8):
    """a thin arrow head, drawn large and reduced (smooth edges in the 32-bit image)"""
    big = Image.new("RGBA", (s * scale, s * scale), (0, 0, 0, 0)); d = ImageDraw.Draw(big); u = s * scale / 16.0
    y0, y1 = (10.5, 5.5) if up else (5.5, 10.5)
    w = max(round(1.4 * u), 1)
    d.line([(3 * u, y0 * u), (8 * u, y1 * u), (13 * u, y0 * u)], fill=K, width=w, joint="curve")
    return big.resize((s, s), Image.LANCZOS) if scale > 1 else big


def build_chevron(up, name, out):
    """16, 20, 24 and 32 px, each as a 32-bit and a 16-colour image"""
    import struct
    ents = []
    for s in (16, 20, 24, 32):
        im = chevron(s, up)
        hard = im.copy(); hard.putdata([(0, 0, 0, 255) if a >= 110 else (0, 0, 0, 0) for (_, _, _, a) in im.getdata()])
        for pic, deep, flat in ((im, (s,), ()), (hard, (), (s,))):
            t = os.path.join(out, name + ".tmp")
            write_ico(t, pic, deep=deep, flat=flat)
            b = open(t, "rb").read(); os.remove(t)
            sz, off = struct.unpack_from("<II", b, 6 + 8)
            ents.append((b[6:14], b[off:off + sz]))
    off = 6 + 16 * len(ents); dirs = b""; data = b""
    for e8, img in ents:
        dirs += e8 + struct.pack("<II", len(img), off + len(data)); data += img
    open(os.path.join(out, name), "wb").write(struct.pack("<HHH", 0, 1, len(ents)) + dirs + data)


def build(fn, name, out):
    big = fn(32)
    # icowrite resizes the base image; draw each size natively instead
    path = os.path.join(out, name)
    write_ico(path, big, deep=(), flat=(32,))
    small = fn(16)
    p16 = path + ".16"
    write_ico(p16, small, deep=(), flat=(16,))
    # merge: one .ICO with the 32 and the 16 px images
    import struct
    def entries(p):
        b = open(p, "rb").read()
        n = struct.unpack_from("<H", b, 4)[0]
        res = []
        for i in range(n):
            e = b[6 + 16 * i: 22 + 16 * i]
            sz, off = struct.unpack_from("<II", e, 8)
            res.append((e[:8], b[off:off + sz]))
        return res
    ents = entries(path) + entries(p16)
    hdr = struct.pack("<HHH", 0, 1, len(ents))
    off = 6 + 16 * len(ents)
    dirs = b""; data = b""
    for e8, img in ents:
        dirs += e8 + struct.pack("<II", len(img), off + len(data))
        data += img
    open(path, "wb").write(hdr + dirs + data)
    os.remove(p16)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "res")
    build(lambda s: folder(s), "RXFOLDER.ICO", out)
    build(lambda s: folder(s, True), "RXFOPEN.ICO", out)
    build(document, "RXDOC.ICO", out)
    build(program, "RXEXE.ICO", out)
    build(drive, "RXDRIVE.ICO", out)
    build_chevron(False, "RXCHEVDN.ICO", out)
    build_chevron(True, "RXCHEVUP.ICO", out)


if __name__ == "__main__":
    main()
