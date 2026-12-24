#!/usr/bin/env python3
"""mkbigc.py SRC.raw DST.raw [MB] - a bigger FAT16 boot disk (32K clusters, at most 2047 MB) with the files, attributes and boot code of SRC (all files but PAGEFILE.SYS)"""
import sys, struct, os, subprocess, tempfile
src, dst = sys.argv[1:3]; mb = int(sys.argv[3]) if len(sys.argv) > 3 else 2040
H, S = 128, 63          # what SeaBIOS makes of a disk of 1 to 2 GB ("large" translation)
tot = mb * 2048 // (H * S) * (H * S); part = tot - 63
b = bytearray(open(src, 'rb').read(64 * 512)); mbr = b[:512]; bs = bytearray(b[63 * 512:64 * 512])
def chs(l):
    c, r = divmod(l, H * S); h, s = divmod(r, S); c = min(c, 1023); return bytes((h, (s + 1) | (c >> 2 & 0xc0), c & 255))
mbr[446:510] = bytes(64)
mbr[446:462] = bytes([0x80]) + chs(63) + bytes([6]) + chs(tot - 1) + struct.pack('<II', 63, part)
spc = 64; root = 512; spf = 0
for _ in range(20): spf = -(-((part - 1 - 2 * spf - root // 16) // spc + 2) * 2 // 512)
struct.pack_into('<HBHBHHBHHHII', bs, 11, 512, spc, 1, 2, root, 0, 0xF8, spf, S, H, 63, part)
with open(dst, 'wb') as f:
    f.truncate(tot * 512); f.write(mbr); f.seek(63 * 512); f.write(bs)
    for k in range(2): f.seek((63 + 1 + k * spf) * 512); f.write(b'\xf8\xff\xff\xff')
rc = tempfile.NamedTemporaryFile('w', suffix='.rc', delete=False)
rc.write('mtools_skip_check=1\ndrive x: file="%s" offset=32256\ndrive y: file="%s" offset=32256\n' % (os.path.abspath(src), os.path.abspath(dst))); rc.close()
e = dict(os.environ, MTOOLSRC=rc.name)
ls = subprocess.run(['mdir', '-b', '-a', 'x:/'], capture_output=True, text=True, env=e).stdout.split('\n')
for n in [x.strip() for x in ls if x.strip()]:
    if n.upper().rstrip('/').endswith('PAGEFILE.SYS'): continue
    r = subprocess.run(['mcopy', '-s', '-p', '-m', '-Q', n.rstrip('/'), 'y:/'], capture_output=True, text=True, env=e)
    print(n, r.returncode, r.stderr[:200])
print(subprocess.run(['mdir', 'y:/'], capture_output=True, text=True, env=e).stdout[-400:])
os.unlink(rc.name)
