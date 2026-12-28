#!/usr/bin/env python3
"""mkhhbmp.py DLLS OUTDIR - the pictures of HTML Help's window (HHCTRL.OCX) from Wine's own .bmp files.

hhtoolbar.bmp: Wine's six, then back, forward, properties and print out of COMCTL32's sets (Wine asks the common controls for
those: a system's COMCTL32 may have other pictures there or none).  hhtreeview.bmp: as it is.  Both become pictures of 24 bits;
what was clear is magenta, soft edges are mixed with the button face or the window's white: common controls before version 6
know no alpha channel.  Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001; GPL-2.0.
"""
import struct, sys


def read(p):
    b = open(p, "rb").read(); off, hs, w, h, pl, bpp, comp = struct.unpack_from("<I4xI" if 0 else "<IIiiHHI", b, 10)
    if bpp != 32: raise SystemExit("%s: %d bits" % (p, bpp))
    m = struct.unpack_from("<4I", b, 54) if comp == 3 else (0xFF0000, 0xFF00, 0xFF, 0xFF000000)
    sh = [(x & -x).bit_length() - 1 for x in m]; rows = []
    for y in range(abs(h)):
        r = struct.unpack_from("<%dI" % w, b, off + (abs(h) - 1 - y if h > 0 else y) * w * 4)
        rows.append([tuple((v & m[k]) >> sh[k] for k in range(4)) for v in r])
    return rows


def flat(px, ground):
    r, g, b, a = px
    if a < 96: return (255, 0, 255)
    return tuple((c * a + q * (255 - a)) // 255 for c, q in zip((r, g, b), ground))


def write(p, rows, ground):
    w, h = len(rows[0]), len(rows); st = (w * 3 + 3) // 4 * 4; o = bytearray()
    for r in reversed(rows):
        l = b"".join(bytes(flat(x, ground)[::-1]) for x in r); o += l + bytes(st - len(l))
    open(p, "wb").write(struct.pack("<2sIII", b"BM", 54 + len(o), 0, 54) + struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, len(o), 0, 0, 0, 0) + o)


d, out = sys.argv[1:3]
own, hist, std = (read(d + "/" + n) for n in ("hhctrl.ocx/hhtoolbar.bmp", "comctl32/idb_hist_large.bmp", "comctl32/idb_std_large.bmp"))
part = lambda s, k: [r[k * 24:k * 24 + 24] for r in s]
sets = [own, part(hist, 0), part(hist, 1), part(std, 10), part(std, 14)]          # HIST_BACK, HIST_FORWARD, STD_PROPERTIES, STD_PRINT
write(out + "/hhtoolbar.bmp", [sum((s[y] for s in sets), []) for y in range(24)], (192, 192, 192))
write(out + "/hhtreeview.bmp", read(d + "/hhctrl.ocx/hhtreeview.bmp"), (255, 255, 255))
