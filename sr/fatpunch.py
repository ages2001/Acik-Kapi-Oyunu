#!/usr/bin/env python3
"""fatpunch.py IMG [PARTITION_OFFSET=32256] - give the space of a FAT guest disk's free clusters back to the host
(holes in the raw file; the guest sees zeros there).  REFUSES when a running qemu has the file."""
import sys, os, struct, subprocess, ctypes
img = os.path.realpath(sys.argv[1]); off = int(sys.argv[2]) if len(sys.argv) > 2 else 32256
for p in os.listdir('/proc'):
    if p.isdigit():
        try:
            for f in os.listdir('/proc/%s/fd' % p):
                if os.path.realpath('/proc/%s/fd/%s' % (p, f)) == img and int(p) != os.getpid(): sys.exit('REFUSED: in use by process ' + p)
        except OSError: pass
f = open(img, 'r+b'); f.seek(off); b = f.read(512)
bps, spc, res, nf, root, t16, _, sf16 = struct.unpack_from('<HBHBHHBH', b, 11); t32 = struct.unpack_from('<I', b, 32)[0]; sf32 = struct.unpack_from('<I', b, 36)[0]
if b[510:512] != b'\x55\xaa' or bps != 512 or not spc or nf not in (1, 2): sys.exit('no FAT volume there')
tot = t16 or t32; sf = sf16 or sf32; rs = (root * 32 + 511) // 512; data = res + nf * sf + rs; n = (tot - data) // spc
f.seek(off + res * 512); fat = f.read(sf * 512)
w = 16 if n < 65525 else 32
if n < 4085: sys.exit('FAT12: left alone')
val = struct.unpack_from('<%d%s' % (n + 2, 'H' if w == 16 else 'I'), fat)
libc = ctypes.CDLL(None, use_errno=True); libc.fallocate.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int64, ctypes.c_int64]
before = os.stat(img).st_blocks * 512; c = 2; free = 0
while c < n + 2:
    if val[c] & 0x0FFFFFFF: c += 1; continue
    e = c
    while e < n + 2 and not val[e] & 0x0FFFFFFF: e += 1
    a = off + (data + (c - 2) * spc) * 512; l = (e - c) * spc * 512; free += l
    if l >= 4096 and libc.fallocate(f.fileno(), 3, a, l): sys.exit('fallocate: ' + os.strerror(ctypes.get_errno()))
    c = e
f.close(); print('%s: FAT%d, %d MB free in the guest, %d MB given back' % (img, w, free >> 20, (before - os.stat(img).st_blocks * 512) >> 20))
