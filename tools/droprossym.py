#!/usr/bin/env python3
"""droprossym.py FILE... - removes the ".rossym" section of ReactOS's DLLs and programs

by the Retro Driver Consortium (initial development: ages2001)

ReactOS's build puts the debugging symbols for its own kernel's back traces
into the last section of every file: half of the size of the DLLs in
runtime/rosrt/, of no use anywhere else.  The code and all other sections
stay as they are; the section count, image size and checksum follow.
"""
import struct
import sys


def drop(path):
    d = bytearray(open(path, "rb").read())
    pe = struct.unpack_from("<I", d, 0x3C)[0]
    if d[:2] != b"MZ" or d[pe:pe + 4] != b"PE\0\0":
        return 0
    n, osz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
    tab, opt = pe + 24 + osz, pe + 24
    last = tab + 40 * (n - 1)
    if bytes(d[last:last + 8]).rstrip(b"\0") != b".rossym":
        return 0
    va, raw, ptr = struct.unpack_from("<I", d, last + 12)[0], *struct.unpack_from("<II", d, last + 16)
    if ptr + raw < len(d) - 0x200:              # something behind it (a signature): leave the file alone
        return 0
    for i in range(16):                         # no directory may point into it
        a, z = struct.unpack_from("<II", d, opt + 96 + 8 * i)
        if i < struct.unpack_from("<I", d, opt + 92)[0] and z and a >= va and i != 4:
            return 0
    del d[ptr:]
    d[last:last + 40] = bytes(40)
    struct.pack_into("<H", d, pe + 6, n - 1)
    struct.pack_into("<I", d, opt + 56, va)     # SizeOfImage: up to where it began
    struct.pack_into("<II", d, pe + 12, 0, 0)   # no COFF symbols
    struct.pack_into("<I", d, opt + 64, 0)
    if len(d) & 1:
        d.append(0)
    s = 0
    for (v,) in struct.iter_unpack("<H", d):
        s += v
        s = (s & 0xFFFF) + (s >> 16)
    struct.pack_into("<I", d, opt + 64, s + len(d))
    open(path, "wb").write(d)
    return raw


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    t = 0
    for f in sys.argv[1:]:
        r = drop(f)
        t += r
        print("%-40s %s" % (f.rsplit("/", 1)[-1], "%d bytes less" % r if r else "left as it is"))
    print(t, "bytes in all")
