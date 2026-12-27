#!/usr/bin/env python3
"""mkappico.py - per-application icon set for a RetroExtender package

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkappico.py APP.EXE OUTDIR BASE

Extracts the application's main icon from APP.EXE (a program without icons
gets a plain window pictogram) and writes, in OUTDIR:

    BASE.ICO      the application icon (48/32/24/16, 32bpp)
    BASEU.ICO     the uninstall icon: the application icon with a red X
    BASE16.ICO    16-colour 32/16 px variants for Program Manager (NT 3.x),
    BASEU16.ICO   whose ExtractIcon cannot read 32bpp images

BASE must be at most 6 characters so every name stays 8.3.
"""
import io
import os
import struct
import sys

import pefile
from PIL import Image, ImageDraw

RED = (214, 40, 40, 255)
WHITE = (255, 255, 255, 255)


def main_icon_ico(exe):
    """Rebuild the first RT_GROUP_ICON of exe as .ico bytes."""
    pe = pefile.PE(exe)
    icons, groups = {}, []
    for t in getattr(pe, "DIRECTORY_ENTRY_RESOURCE", None) and pe.DIRECTORY_ENTRY_RESOURCE.entries or []:
        for n in t.directory.entries:
            for lang in n.directory.entries:
                d = lang.data.struct
                data = pe.get_data(d.OffsetToData, d.Size)
                if t.id == 3:
                    icons[n.id] = data
                elif t.id == 14:
                    groups.append(data)
    if not groups:
        return None
    g = groups[0]
    _, _, count = struct.unpack_from("<HHH", g, 0)
    ents, blobs = [], []
    for i in range(count):
        w, h, c, r, planes, bpp, size, nid = struct.unpack_from("<BBBBHHIH", g, 6 + i * 14)
        if nid in icons:
            ents.append((w, h, c, r, planes, bpp, len(icons[nid])))
            blobs.append(icons[nid])
    out = io.BytesIO()
    out.write(struct.pack("<HHH", 0, 1, len(ents)))
    off = 6 + 16 * len(ents)
    for e, b in zip(ents, blobs):
        out.write(struct.pack("<BBBBHHII", *e, off))
        off += len(b)
    for b in blobs:
        out.write(b)
    return out.getvalue()


def plain_icon():
    """The icon for a program that has none: a small window, as the shell shows for such programs."""
    im = Image.new("RGBA", (48, 48), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rectangle((5, 8, 42, 39), fill=WHITE, outline=(0, 0, 0, 255))
    d.rectangle((6, 9, 41, 15), fill=(0, 0, 128, 255))
    d.line((5, 16, 42, 16), fill=(0, 0, 0, 255))
    d.rectangle((6, 40, 43, 40), fill=(128, 128, 128, 255))
    d.rectangle((43, 9, 43, 40), fill=(128, 128, 128, 255))
    return im


def best_image(ico_bytes):
    im = Image.open(io.BytesIO(ico_bytes))
    sizes = sorted(im.info.get("sizes", {im.size}), key=lambda s: -s[0])
    im.size = sizes[0]
    return im.convert("RGBA")


def add_red_x(img):
    sz = img.size[0]
    S = sz * 8
    big = img.resize((S, S), Image.LANCZOS).copy()
    d = ImageDraw.Draw(big)
    pad, w = int(S * 0.14), int(S * 0.11)
    for col, wd in ((WHITE, w + int(S * 0.05)), (RED, w)):
        d.line((pad, pad, S - pad, S - pad), fill=col, width=wd)
        d.line((S - pad, pad, pad, S - pad), fill=col, width=wd)
    return big.resize((sz, sz), Image.LANCZOS)


def write_ico(path, base):
    # uncompressed 16-colour and 32-bit images (tools/icowrite.py): a file
    # with PNG images or with 32-bit images only shows as the generic icon on
    # the systems RetroExtender is for
    from icowrite import write_ico as w
    w(path, base)


def write_16c(path, base):
    """Minimal 4bpp ICO (32 and 16 px) with a 1bpp AND mask."""
    imgs = []
    for s in (32, 16):
        im = base.resize((s, s), Image.LANCZOS)
        alpha = im.split()[3]
        flat = Image.new("RGB", (s, s), (0, 0, 0))
        flat.paste(im, mask=alpha)
        q = flat.quantize(colors=16)
        pal = (q.getpalette() or [])[:48]
        pal += [0] * (48 - len(pal))
        rowx = ((s * 4 + 31) // 32) * 4
        rowa = ((s + 31) // 32) * 4
        xor = bytearray()
        andm = bytearray()
        px = q.load()
        for y in range(s - 1, -1, -1):
            row = bytearray(rowx)
            arow = bytearray(rowa)
            for x in range(s):
                v = px[x, y] & 15
                row[x // 2] |= (v << 4) if x % 2 == 0 else v
                if alpha.getpixel((x, y)) < 128:
                    arow[x // 8] |= 0x80 >> (x % 8)
            xor += row
            andm += arow
        hdr = struct.pack("<IiiHHIIiiII", 40, s, s * 2, 1, 4, 0,
                          len(xor) + len(andm), 0, 0, 16, 0)
        palb = b"".join(bytes((pal[i * 3 + 2], pal[i * 3 + 1], pal[i * 3], 0))
                        for i in range(16))
        imgs.append((s, hdr + palb + bytes(xor) + bytes(andm)))
    out = io.BytesIO()
    out.write(struct.pack("<HHH", 0, 1, len(imgs)))
    off = 6 + 16 * len(imgs)
    for s, b in imgs:
        out.write(struct.pack("<BBBBHHII", s, s, 16, 0, 1, 4, len(b), off))
        off += len(b)
    for _, b in imgs:
        out.write(b)
    open(path, "wb").write(out.getvalue())


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    exe, outdir, base = argv
    if len(base) > 5:
        raise SystemExit("BASE must be <= 5 chars: BASEU16.ICO has to be an 8.3 name")
    os.makedirs(outdir, exist_ok=True)
    ico = main_icon_ico(exe)
    if ico is None:
        print("no icon in %s: using the plain program icon" % os.path.basename(exe))
    app = best_image(ico) if ico else plain_icon()
    uni = add_red_x(app.resize((48, 48), Image.LANCZOS))
    write_ico(os.path.join(outdir, base + ".ICO"), app)
    write_ico(os.path.join(outdir, base + "U.ICO"), uni)
    write_16c(os.path.join(outdir, base + "16.ICO"), app)
    write_16c(os.path.join(outdir, base + "U16.ICO"), uni)
    uni.save(os.path.join(outdir, "_%sU.png" % base))
    print("icons:", ", ".join(base + s for s in (".ICO", "U.ICO", "16.ICO", "U16.ICO")))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
