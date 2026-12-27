#!/usr/bin/env python3
"""mkrxa.py - pack a directory tree into PAYLOAD.RXA for REXSETUP

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkrxa.py SRCDIR OUT.RXA [--exclude NAME ...]

Windows NT 3.1's FAT keeps only 8.3 names (VFAT arrived with NT 3.5 and
Windows 95), and ISO 9660 media without Joliet are 8.3 too.  A program whose
files have long names (Firefox: mozavcodec.dll, dependentlibs.list,
application.ini, ...) therefore ships its payload as one 8.3-named archive,
which REXSETUP unpacks with the real names onto a drive that keeps them
(NTFS / HPFS on NT 3.1, any drive on NT 3.5+ / 9x).  Declare LongNames=1 in
the package's REXPKG.INI.

Format (little-endian, stored, no compression):
    "REXARC1\\n"  u32 entry count
    per entry: u16 kind (0 file, 1 directory)  u16 name length  name (ANSI,
               relative, '\\' separators)  [files: u32 size  bytes]
Directories precede their contents.
"""
import argparse
import os
import struct
import sys


def walk(root, excl):
    out = []
    for dp, dns, fns in os.walk(root):
        dns.sort()
        rel = os.path.relpath(dp, root)
        if rel != ".":
            out.append((1, rel.replace("/", "\\"), None))
        for fn in sorted(fns):
            if rel == "." and fn.upper() in excl:
                continue
            r = fn if rel == "." else os.path.join(rel, fn)
            out.append((0, r.replace("/", "\\"), os.path.join(dp, fn)))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--exclude", action="append", default=[],
                    help="top-level file to leave out (it stays a plain package file)")
    a = ap.parse_args()
    excl = {e.upper() for e in a.exclude}
    ents = walk(a.src, excl)
    total = 0
    with open(a.out, "wb") as fh:
        fh.write(b"REXARC1\n" + struct.pack("<I", len(ents)))
        for kind, rel, path in ents:
            nm = rel.encode("cp1252")
            if len(nm) >= 260:
                sys.exit("name too long for MAX_PATH: " + rel)
            fh.write(struct.pack("<HH", kind, len(nm)) + nm)
            if kind == 0:
                sz = os.path.getsize(path)
                if sz >= 1 << 32:
                    sys.exit("file over 4 GB: " + rel)
                fh.write(struct.pack("<I", sz))
                with open(path, "rb") as src:
                    while True:
                        b = src.read(1 << 20)
                        if not b:
                            break
                        fh.write(b)
                total += sz
    nf = sum(1 for e in ents if e[0] == 0)
    print("%s: %d files, %d dirs, %.1f MB" % (a.out, nf, len(ents) - nf, total / 1e6))


if __name__ == "__main__":
    main()
