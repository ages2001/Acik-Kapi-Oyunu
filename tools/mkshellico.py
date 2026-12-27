#!/usr/bin/env python3
"""mkshellico.py - the shell icons REXSHIM carries for Windows NT 3.x

by the Retro Driver Consortium (initial development: ages2001)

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
    7 RXFLOPPY  3.5" drive        8 RXCDROM  CD-ROM drive
    9 RXCOMPUT  My Computer      10 RXDESK   desktop
   11 RXPRINT   printer          12 RXNET    network
   13 RXPROGS   programs folder  14 RXFIND   find
   15 RXHELP    help             16 RXBIN    recycle bin
   17 RXCTRL    settings
                (what programs take from SHELL32.DLL by number - ExtractIcon
                (shell32.dll, 39) - shimapi146.c has the list)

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


R = (255, 0, 0, 255)
C = (0, 255, 255, 255)
DC = (0, 128, 128, 255)
LB = (0, 0, 255, 255)


def grid(s):
    """a 32 x 32 (or 16 x 16) canvas, a box and a line in its pixels"""
    im = canvas(s); d = ImageDraw.Draw(im)
    def box(x0, y0, x1, y1, fill, outline=K):
        d.rectangle([x0, y0, x1, y1], fill=fill, outline=outline)
    def line(c, *p):
        d.line(list(p), fill=c)
    return im, d, box, line


def floppydrive(s):
    im, d, box, line = grid(s)
    if s == 32:
        box(2, 14, 29, 24, G); line(W, 3, 15, 28, 15); line(DG, 3, 23, 28, 23); box(6, 18, 20, 19, K); box(23, 19, 26, 20, GR, None)
        box(9, 3, 22, 16, LB); box(12, 4, 19, 8, G, None); box(16, 5, 17, 7, K, None); box(11, 11, 20, 16, W, None); line(DG, 12, 13, 19, 13)
    else:
        box(1, 7, 14, 12, G); line(W, 2, 8, 13, 8); line(K, 3, 10, 9, 10); box(11, 10, 12, 10, GR, None)
        box(4, 1, 11, 7, LB); box(6, 2, 9, 3, G, None); box(6, 5, 9, 6, W, None)
    return im


def disc(d, x0, y0, x1, y1):
    d.ellipse([x0, y0, x1, y1], fill=W, outline=K)
    w = x1 - x0
    d.pieslice([x0 + 1, y0 + 1, x1 - 1, y1 - 1], 200, 235, fill=C); d.pieslice([x0 + 1, y0 + 1, x1 - 1, y1 - 1], 20, 55, fill=Y)
    a, b = x0 + round(w * .36), x1 - round(w * .36)
    d.ellipse([a, a - x0 + y0, b, b - x0 + y0], fill=G, outline=DG)


def cddrive(s):
    im, d, box, line = grid(s)
    if s == 32:
        box(2, 18, 29, 27, G); line(W, 3, 19, 28, 19); line(DG, 3, 26, 28, 26); box(5, 22, 21, 23, K); box(24, 22, 26, 23, GR, None)
        disc(d, 6, 2, 25, 21)
    else:
        box(1, 9, 14, 14, G); line(W, 2, 10, 13, 10); line(K, 3, 12, 9, 12); box(11, 12, 12, 12, GR, None); disc(d, 3, 0, 12, 9)
    return im


def computer(s):
    im, d, box, line = grid(s)
    if s == 32:
        box(4, 3, 27, 20, G); line(W, 5, 4, 26, 4); line(W, 5, 4, 5, 19); box(7, 6, 24, 17, DC); line(DG, 26, 5, 26, 19)
        box(2, 21, 29, 27, G); line(W, 3, 22, 28, 22); box(17, 24, 26, 25, K); box(4, 24, 6, 25, GR, None); box(6, 28, 25, 29, DG)
    else:
        box(2, 1, 13, 9, G); box(3, 2, 12, 8, DC, DG); box(1, 10, 14, 13, G); line(K, 8, 12, 12, 12); box(3, 12, 3, 12, GR, None)
    return im


def desktop(s):
    im, d, box, line = grid(s)
    if s == 32:
        box(1, 4, 30, 27, DC); box(1, 23, 30, 27, G); box(3, 24, 8, 26, W); box(4, 7, 9, 11, Y); box(4, 14, 9, 19, W); line(DG, 5, 16, 8, 16)
        d.polygon([(26, 7), (14, 19), (12, 21), (11, 20), (13, 18), (25, 6)], fill=W, outline=K)
    else:
        box(0, 2, 15, 13, DC); box(0, 11, 15, 13, G); box(1, 12, 3, 12, W, None); box(2, 4, 5, 6, Y); line(W, 12, 4, 7, 9)
    return im


def printer(s):
    im, d, box, line = grid(s)
    if s == 32:
        d.polygon([(9, 3), (24, 3), (21, 13), (6, 13)], fill=W, outline=K); line(DG, 11, 6, 20, 6); line(DG, 10, 9, 19, 9)
        box(3, 13, 28, 23, G); line(W, 4, 14, 27, 14); line(DG, 4, 22, 27, 22); box(6, 17, 21, 18, K); box(24, 17, 26, 18, GR, None); box(6, 23, 25, 27, W)
    else:
        d.polygon([(5, 1), (12, 1), (10, 6), (3, 6)], fill=W, outline=K); box(1, 6, 14, 11, G); line(W, 2, 7, 13, 7); line(K, 3, 9, 10, 9)
        box(12, 9, 12, 9, GR, None); box(3, 11, 12, 13, W)
    return im


def network(s):
    im, d, box, line = grid(s)
    def pc(x, y, w):
        h = w * 3 // 4
        box(x, y, x + w, y + h, G); box(x + 2 * w // 12, y + 2 * w // 12, x + w - 2 * w // 12, y + h - 2 * w // 12, DC); box(x - 1, y + h + 1, x + w + 1, y + h + 1 + w // 5, G)
    if s == 32:
        line(K, 9, 15, 9, 28); line(K, 9, 28, 22, 28); line(K, 22, 28, 22, 24); pc(3, 2, 13); pc(15, 12, 13)
    else:
        line(K, 4, 8, 4, 14); line(K, 4, 14, 10, 14); pc(2, 1, 6); pc(8, 6, 6)
    return im


def programs(s):
    """the programs / start menu folder: a folder with a window on it"""
    im = folder(s); d = ImageDraw.Draw(im)
    x0, y0, x1, y1 = (12, 13, 29, 28) if s == 32 else (6, 7, 14, 14)
    d.rectangle([x0, y0, x1, y1], fill=W, outline=K); d.rectangle([x0, y0, x1, y0 + (4 if s == 32 else 2)], fill=B, outline=K)
    if s == 32:
        for k in (20, 23, 26):
            d.rectangle([15, k - 1, 16, k], fill=DY); d.line([19, k, 26, k], fill=DG)
    return im


def find(s):
    im = document(s); d = ImageDraw.Draw(im)
    if s == 32:
        d.line([21, 21, 28, 28], fill=K, width=3); d.ellipse([10, 9, 23, 22], fill=C, outline=K); d.arc([12, 11, 21, 20], 180, 260, fill=W)
    else:
        d.line([10, 10, 14, 14], fill=K, width=2); d.ellipse([4, 4, 11, 11], fill=C, outline=K)
    return im


def helpbook(s):
    im, d, box, line = grid(s)
    if s == 32:
        box(5, 3, 26, 28, B); line(K, 8, 3, 8, 28); box(7, 26, 26, 28, W)
        q = ["01110", "11011", "00011", "00110", "01100", "01100", "00000", "01100"]; z = 2; x, y = 12, 7
    else:
        box(2, 1, 13, 14, B); box(3, 13, 13, 14, W); q = ["0110", "1001", "0010", "0100", "0000", "0100"]; z = 1; x, y = 6, 4
    for j, r in enumerate(q):
        for i, c in enumerate(r):
            if c == "1":
                d.rectangle([x + i * z, y + j * z, x + i * z + z - 1, y + j * z + z - 1], fill=Y)
    return im


def bin_(s):
    im, d, box, line = grid(s)
    if s == 32:
        d.polygon([(6, 8), (25, 8), (22, 28), (9, 28)], fill=G, outline=K); d.ellipse([5, 4, 26, 11], fill=DG, outline=K); d.arc([6, 5, 25, 11], 150, 390, fill=W)
        for a, b in ((11, 12), (15, 15), (20, 19)):
            line(DG, a, 13, b, 26)
    else:
        d.polygon([(3, 4), (12, 4), (11, 14), (4, 14)], fill=G, outline=K); d.ellipse([3, 2, 12, 5], fill=DG, outline=K); line(DG, 6, 7, 6, 12); line(DG, 9, 7, 9, 12)
    return im


def settings(s):
    """a window with controls"""
    im, d, box, line = grid(s)
    if s == 32:
        box(3, 4, 28, 27, G); box(3, 4, 28, 9, B)
        for k, x in ((14, 9), (19, 18), (24, 13)):
            line(K, 7, k, 24, k); box(x, k - 2, x + 3, k + 2, W)
    else:
        box(1, 2, 14, 13, G); box(1, 2, 14, 4, B); line(K, 3, 7, 12, 7); line(K, 3, 10, 12, 10); box(5, 6, 6, 8, W); box(9, 9, 10, 11, W)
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
    for fn, name in ((floppydrive, "RXFLOPPY"), (cddrive, "RXCDROM"), (computer, "RXCOMPUT"), (desktop, "RXDESK"), (printer, "RXPRINT"), (network, "RXNET"),
                     (programs, "RXPROGS"), (find, "RXFIND"), (helpbook, "RXHELP"), (bin_, "RXBIN"), (settings, "RXCTRL")):
        build(fn, name + ".ICO", out)


if __name__ == "__main__":
    main()
