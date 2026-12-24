# imps.py FILE [DLLPART] : imports and delay imports, read with seeks (for very large files)
import struct, sys
f = open(sys.argv[1], 'rb'); want = sys.argv[2].lower() if len(sys.argv) > 2 else ''
def rd(o, n): f.seek(o); return f.read(n)
pe = struct.unpack('<I', rd(0x3C, 4))[0]; h = rd(pe, 24); n = struct.unpack_from('<H', h, 6)[0]; osz = struct.unpack_from('<H', h, 20)[0]
opt = rd(pe + 24, osz); w64 = struct.unpack_from('<H', opt, 0)[0] == 0x20B; dd = 112 if w64 else 96
sec = [struct.unpack_from('<IIII', rd(pe + 24 + osz + 40 * i, 40), 8) for i in range(n)]
def off(r):
    for vs, va, rs, p in sec:
        if va <= r < va + max(vs, rs): return r - va + p
    return None
def s(r):
    b = rd(off(r), 4096); return b[:b.index(0)][:300].decode('latin-1')
def names(r):
    o = off(r); out = []; k = 8 if w64 else 4
    while True:
        v = int.from_bytes(rd(o, k), 'little'); o += k
        if not v: return out
        out.append('#%d' % (v & 0xFFFF) if v >> (k * 8 - 1) else s(v + 2))
for idx, sz, nm in ((1, 20, 'import'), (13, 32, 'delay')):
    r = struct.unpack_from('<I', opt, dd + 8 * idx)[0]
    if not r: continue
    o = off(r)
    while True:
        d = struct.unpack('<%dI' % (sz // 4), rd(o, sz)); o += sz
        name = d[3] if idx == 1 else d[1]
        if not name: break
        dll = s(name)
        if want in dll.lower():
            t = (d[0] or d[4]) if idx == 1 else d[4]
            print(nm, dll, ' '.join(names(t)))
