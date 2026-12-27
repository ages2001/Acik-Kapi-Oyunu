#!/usr/bin/env python3
"""mkswf.py - build REXTEST.SWF, the Flash package validation movie

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkswf.py OUT.SWF

A one-frame SWF 8 movie: a blue banner shape plus a dynamic text field that
ActionScript fills with "RetroExtender Flash test OK", the player's own
$version string and the result of a little arithmetic.  If the text
appears on screen, the player loaded, rendered vector shapes, ran AS1/AS2
bytecode and drew device-font text - all on the host being tested.
"""
import struct
import sys


def tag(code, data):
    if len(data) < 0x3F:
        return struct.pack("<H", (code << 6) | len(data)) + data
    return struct.pack("<HI", (code << 6) | 0x3F, len(data)) + data


def bits_rect(x0, x1, y0, y1):
    vals = [x0, x1, y0, y1]
    nb = max(max(abs(v) for v in vals).bit_length() + 1, 2)
    b = "{:05b}".format(nb) + "".join(format(v & ((1 << nb) - 1), "0%db" % nb) for v in vals)
    b += "0" * ((8 - len(b) % 8) % 8)
    return bytes(int(b[i:i + 8], 2) for i in range(0, len(b), 8))


def cstr(s):
    return s.encode("latin1") + b"\0"


def matrix(tx, ty):
    nb = max(tx.bit_length(), ty.bit_length()) + 2
    b = "0" + "0" + "{:05b}".format(nb) + format(tx, "0%db" % nb) + format(ty, "0%db" % nb)
    b += "0" * ((8 - len(b) % 8) % 8)
    return bytes(int(b[i:i + 8], 2) for i in range(0, len(b), 8))


class Bits:
    def __init__(self):
        self.s = ""

    def u(self, v, n):
        self.s += format(v & ((1 << n) - 1), "0%db" % n)

    def done(self):
        s = self.s + "0" * ((8 - len(self.s) % 8) % 8)
        return bytes(int(s[i:i + 8], 2) for i in range(0, len(s), 8))


def rect_shape(cid, w, h, rgb):
    """DefineShape: one solid-filled rectangle (0,0)-(w,h) in twips."""
    out = struct.pack("<H", cid) + bits_rect(0, w, 0, h)
    out += b"\x01" + b"\x00" + bytes(rgb)          # 1 fill: solid
    out += b"\x00"                                 # 0 line styles
    b = Bits()
    b.u(1, 4)
    b.u(0, 4)                                      # NumFillBits=1 NumLineBits=0
    nb = max(w, h).bit_length() + 2
    # style change: moveto(0,0) + fill0=1
    b.u(0, 1); b.u(0, 1); b.u(0, 1); b.u(0, 1); b.u(1, 1); b.u(1, 1)
    b.u(nb, 5); b.u(0, nb); b.u(0, nb)
    b.u(1, 1)
    for dx, dy in ((w, 0), (0, h), (-w, 0), (0, -h)):  # straight edges
        b.u(1, 1); b.u(1, 1); b.u(nb - 2, 4)
        if dx and not dy:
            b.u(0, 1); b.u(0, 1); b.u(dx, nb)
        else:
            b.u(0, 1); b.u(1, 1); b.u(dy, nb)
    b.u(0, 6)                                      # end shape
    return tag(2, out + b.done())


def edit_text(cid, fid, w, h, var, size, rgb):
    f1 = 0x20 | 0x08 | 0x04 | 0x01                 # WordWrap HasTextColor ReadOnly HasFont
    f2 = 0x10 | 0x20                               # NoSelect HasLayout
    d = struct.pack("<H", cid) + bits_rect(0, w, 0, h) + bytes([f1 | 0x40, f2])
    d += struct.pack("<HH", fid, size) + bytes(rgb) + b"\xff"
    d += struct.pack("<BHHHh", 0, 60, 60, 0, 40) + cstr(var)
    return tag(37, d)


def push(*vals):
    body = b""
    for v in vals:
        body += (b"\x07" + struct.pack("<i", v)) if isinstance(v, int) else (b"\x00" + cstr(v))
    return b"\x96" + struct.pack("<H", len(body)) + body


def build():
    W, H = 9600, 4800                              # 480 x 240 px
    tags = tag(9, bytes((0x20, 0x20, 0x28)))       # SetBackgroundColor
    tags += rect_shape(1, W - 800, 2600, (0x1E, 0x6F, 0xD8))
    tags += tag(26, bytes([0x06]) + struct.pack("<HH", 1, 1) + matrix(400, 400))
    font = cstr("_sans")[:-1]
    tags += tag(48, struct.pack("<HBBB", 2, 0x00, 1, len(font)) + font + struct.pack("<HH", 0, 0))
    tags += edit_text(3, 2, W - 1200, H - 800, "msg", 360, (0xFF, 0xFF, 0xFF))
    tags += tag(26, bytes([0x06]) + struct.pack("<HH", 2, 3) + matrix(600, 520))
    act = push("msg", "RetroExtender Flash test OK\r\rPlayer: ")
    act += push("$version") + b"\x1c" + b"\x47"      # GetVariable $version
    act += push("\r6 x 7 = ") + b"\x47" + push(6, 7) + b"\x0c" + b"\x47"
    act += b"\x1d"                                 # SetVariable msg
    act += b"\x07"                                 # Stop
    tags += tag(12, act + b"\0")
    tags += tag(1, b"") + tag(0, b"")
    body = bits_rect(0, W, 0, H) + struct.pack("<HH", 12 << 8, 1) + tags
    return b"FWS" + bytes([8]) + struct.pack("<I", 8 + len(body)) + body


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(2)
    open(sys.argv[1], "wb").write(build())
    print("wrote", sys.argv[1])
