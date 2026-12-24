"""fatpunch.py DISK.raw : gives the host back what the free clusters of a FAT16 disk image take (VM off)"""
import sys, os, struct, ctypes
f = sys.argv[1]; fd = os.open(f, os.O_RDWR); lc = ctypes.CDLL(None, use_errno=True)
m = os.pread(fd, 512, 0); st = struct.unpack_from('<I', m, 0x1BE + 8)[0] * 512
b = os.pread(fd, 512, st); bps, spc, rsv, nf, root, ts, _, spf = struct.unpack_from('<HBHBHHBH', b, 11); ts = ts or struct.unpack_from('<I', b, 32)[0]
assert b[54:62].startswith(b'FAT16') and spf and bps == 512, b[54:62]
data = rsv + nf * spf + (root * 32 + 511) // 512; n = (ts - data) // spc; fat = os.pread(fd, spf * 512, st + rsv * 512)
before = os.stat(f).st_blocks // 2048; free = 0; i = 2
e = struct.unpack('<%dH' % (len(fat) // 2), fat)
while i < n + 2:
    if e[i]: i += 1; continue
    j = i
    while j < n + 2 and not e[j]: j += 1
    free += j - i; off = st + (data + (i - 2) * spc) * 512; ln = (j - i) * spc * 512
    r = lc.fallocate(fd, 3, ctypes.c_long(off), ctypes.c_long(ln))     # PUNCH_HOLE | KEEP_SIZE
    assert r == 0, ctypes.get_errno()
    i = j
os.close(fd); print(f, 'free %d MB of %d; on the host %d -> %d MB' % (free * spc // 2048, n * spc // 2048, before, os.stat(f).st_blocks // 2048))
