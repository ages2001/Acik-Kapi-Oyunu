#!/usr/bin/env python3
"""ttcsplit.py - write one font of a TrueType collection as a plain .ttf

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/ttcsplit.py COLLECTION.ttc INDEX OUT.ttf

Windows NT 3.1 and Windows 95 load .ttf files but not collections (.ttc).
The tables of font INDEX are copied unchanged into a new file with its own
table directory; only the directory, the table offsets and the whole-file
checksum in 'head' are new.  Used by tools/fetchpacks.sh for the REXFONTS
pack (WenQuanYi Zen Hei comes as a collection).
"""
import struct
import sys


def csum(data):
    data += b"\0" * (-len(data) % 4)
    return sum(struct.unpack(">%dL" % (len(data) // 4), data)) & 0xFFFFFFFF


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    d = open(argv[0], "rb").read()
    idx = int(argv[1])
    if d[:4] != b"ttcf":
        print("not a TrueType collection: %s" % argv[0])
        return 1
    n = struct.unpack(">L", d[8:12])[0]
    if not 0 <= idx < n:
        print("the collection holds %d fonts" % n)
        return 1
    off = struct.unpack(">L", d[12 + 4 * idx:16 + 4 * idx])[0]
    ver, nt = struct.unpack(">4sH", d[off:off + 6])
    if ver not in (b"\0\1\0\0", b"true"):
        print("font %d has no TrueType outlines" % idx)
        return 1
    recs = []
    for i in range(nt):
        tag, cs, to, ln = struct.unpack(">4sLLL", d[off + 12 + 16 * i:off + 28 + 16 * i])
        recs.append((tag, d[to:to + ln]))
    recs.sort(key=lambda r: r[0])
    es = 0
    while (2 << es) <= nt:
        es += 1
    sr = 16 << es
    out = bytearray(struct.pack(">4sHHHH", ver, nt, sr, es, nt * 16 - sr))
    pos = 12 + 16 * nt
    body = bytearray()
    headpos = None
    for tag, data in recs:
        if tag == b"head":
            data = data[:8] + b"\0\0\0\0" + data[12:]
            headpos = pos + 8
        out += struct.pack(">4sLLL", tag, csum(bytes(data)), pos, len(data))
        pad = data + b"\0" * (-len(data) % 4)
        body += pad
        pos += len(pad)
    out += body
    if headpos is not None:
        out[headpos:headpos + 4] = struct.pack(">L", (0xB1B0AFBA - csum(bytes(out))) & 0xFFFFFFFF)
    open(argv[2], "wb").write(out)
    print("%s: font %d of %d, %d tables, %d bytes" % (argv[2], idx, n, nt, len(out)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
