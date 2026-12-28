#!/usr/bin/env python3
"""setver.py DLL FILE.rc WINDRES - give a DLL made here before the version resource its .rc has now, without a new link.

The other resources stay; the .rsrc section must have room for the new one.
Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001; GPL-2.0.
"""
import os, struct, subprocess, sys, tempfile
import pefile

dll, rc, windres = sys.argv[1:4]
t = tempfile.mktemp(".res"); subprocess.run([windres, "-O", "res", "-o", t, os.path.basename(rc)], check=True, cwd=os.path.dirname(rc) or "."); r = open(t, "rb").read(); os.unlink(t)
o = 0; blob = None
while o + 8 <= len(r):
    n, h = struct.unpack_from("<II", r, o)
    if n and struct.unpack_from("<HH", r, o + 8) == (0xFFFF, 16): blob = r[o + h:o + h + n]; lang = struct.unpack_from("<H", r, o + h - 10)[0]
    o = (o + h + n + 3) & ~3
if blob is None: raise SystemExit("no version in " + rc)
pe = pefile.PE(dll); s = [x for x in pe.sections if x.Name.startswith(b".rsrc")][0]
e = [e for e in pe.DIRECTORY_ENTRY_RESOURCE.entries if e.id == 16][0].directory.entries[0].directory.entries[0].data.struct
last = max(x.data.struct.OffsetToData + x.data.struct.Size for a in pe.DIRECTORY_ENTRY_RESOURCE.entries for b in a.directory.entries for x in b.directory.entries)
at = e.OffsetToData if len(blob) <= e.Size or e.OffsetToData + e.Size == last else (last + 7) & ~7       # in its old place, or behind the others
if at + len(blob) > s.VirtualAddress + s.SizeOfRawData: raise SystemExit("%s: no room for %d bytes" % (dll, len(blob)))
raw = bytearray(open(dll, "rb").read()); f = s.PointerToRawData + at - s.VirtualAddress
raw[f:f + len(blob)] = blob; struct.pack_into("<II", raw, e.get_file_offset(), at, len(blob)); end = at + len(blob) - s.VirtualAddress
if end > s.Misc_VirtualSize: struct.pack_into("<I", raw, s.get_file_offset() + 8, end)
c = pe.OPTIONAL_HEADER.get_file_offset() + 64; struct.pack_into("<I", raw, c, 0); open(dll, "wb").write(raw)
struct.pack_into("<I", raw, c, pefile.PE(dll).generate_checksum()); open(dll, "wb").write(raw)
print(dll, len(blob))
