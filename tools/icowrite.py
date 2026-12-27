#!/usr/bin/env python3
"""icowrite.py - write Windows icon files every Windows from NT 3.1 on can draw

by the Retro Driver Consortium (initial development: ages2001)

    from icowrite import write_ico
    write_ico(path, rgba_image, deep=(48, 32, 16), flat=(32, 16))

An .ICO written by an imaging library holds PNG-compressed images, which only
Windows Vista and later read, and 32-bit images, which Windows before XP
cannot draw (Windows 95 shows the generic icon - measured).  This writer puts
uncompressed bitmaps in: 16-colour images first (sizes in `flat`, with a
1-bit mask - what Program Manager, Windows 95 and NT 4.0 take), then 32-bit
images with alpha (sizes in `deep`, with a mask as well) for Windows XP.
"""
import io
import struct

from PIL import Image


def _mask(alpha, s):
    rowa = ((s + 31) // 32) * 4
    out = bytearray()
    for y in range(s - 1, -1, -1):
        arow = bytearray(rowa)
        for x in range(s):
            if alpha.getpixel((x, y)) < 128:
                arow[x // 8] |= 0x80 >> (x % 8)
        out += arow
    return bytes(out)


def _flat(im, s):
    alpha = im.split()[3]
    rgb = Image.new("RGB", (s, s), (0, 0, 0))
    rgb.paste(im, mask=alpha)
    q = rgb.quantize(colors=16)
    pal = (q.getpalette() or [])[:48]
    pal += [0] * (48 - len(pal))
    rowx = ((s * 4 + 31) // 32) * 4
    xor = bytearray()
    px = q.load()
    for y in range(s - 1, -1, -1):
        row = bytearray(rowx)
        for x in range(s):
            v = px[x, y] & 15
            row[x // 2] |= (v << 4) if x % 2 == 0 else v
        xor += row
    andm = _mask(alpha, s)
    hdr = struct.pack("<IiiHHIIiiII", 40, s, s * 2, 1, 4, 0, len(xor) + len(andm), 0, 0, 16, 0)
    palb = b"".join(bytes((pal[i * 3 + 2], pal[i * 3 + 1], pal[i * 3], 0)) for i in range(16))
    return hdr + palb + bytes(xor) + andm


def _deep(im, s):
    alpha = im.split()[3]
    xor = bytearray()
    px = im.load()
    for y in range(s - 1, -1, -1):
        for x in range(s):
            r, g, b, a = px[x, y]
            xor += bytes((b, g, r, a))
    andm = _mask(alpha, s)
    hdr = struct.pack("<IiiHHIIiiII", 40, s, s * 2, 1, 32, 0, len(xor) + len(andm), 0, 0, 0, 0)
    return hdr + bytes(xor) + andm


def write_ico(path, base, deep=(48, 32, 16), flat=(32, 16)):
    base = base.convert("RGBA")
    imgs = []
    for s in flat:
        imgs.append((s, 16, 4, _flat(base.resize((s, s), Image.LANCZOS), s)))
    for s in deep:
        imgs.append((s, 0, 32, _deep(base.resize((s, s), Image.LANCZOS), s)))
    out = io.BytesIO()
    out.write(struct.pack("<HHH", 0, 1, len(imgs)))
    off = 6 + 16 * len(imgs)
    for s, colors, bpp, b in imgs:
        out.write(struct.pack("<BBBBHHII", s, s, colors, 0, 1, bpp, len(b), off))
        off += len(b)
    for _, _, _, b in imgs:
        out.write(b)
    with open(path, "wb") as fh:
        fh.write(out.getvalue())
