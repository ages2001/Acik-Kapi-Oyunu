#!/usr/bin/env python3
"""hive.py FILE KEY\\PATH... : values and keys of a registry file of Windows NT (3.1's older cells too)"""
import struct, sys
d = open(sys.argv[1], 'rb').read(); B = 0x1000; H = 8 if struct.unpack_from('<I', d, 0x18)[0] < 2 else 4
def cell(o): return B + o + H
def nk(o):
    p = cell(o); assert d[p:p+2] == b'nk', (hex(o), d[p:p+8])
    flags, = struct.unpack_from('<H', d, p+2); nsub, = struct.unpack_from('<I', d, p+0x14); sub, = struct.unpack_from('<I', d, p+0x1c); nval, = struct.unpack_from('<I', d, p+0x24); val, = struct.unpack_from('<I', d, p+0x28); nl, = struct.unpack_from('<H', d, p+0x48)
    raw = d[p+0x4c:p+0x4c+nl]; return raw.decode('latin1') if flags & 0x20 else raw.decode('utf-16le'), nsub, sub, nval, val
def subs(o):
    n, ns, s, _, _ = nk(o)
    if not ns: return
    def walk(l):
        p = cell(l); sig = d[p:p+2]; c, = struct.unpack_from('<H', d, p+2)
        for i in range(c):
            if sig in (b'lf', b'lh'): yield struct.unpack_from('<I', d, p+4+8*i)[0]
            elif sig == b'li': yield struct.unpack_from('<I', d, p+4+4*i)[0]
            elif sig == b'ri': yield from walk(struct.unpack_from('<I', d, p+4+4*i)[0])
    yield from walk(s)
def vals(o):
    _, _, _, n, v = nk(o)
    for i in range(n):
        q = struct.unpack_from('<I', d, cell(v)+4*i)[0]; p = cell(q); nl, sz, do, ty, fl = struct.unpack_from('<HIIIH', d, p+2)
        raw = d[p+0x14:p+0x14+nl]; name = raw.decode('latin1') if fl & 1 else raw.decode('utf-16le')
        data = d[p+8:p+8+(sz & 0x7fffffff)] if sz & 0x80000000 else d[cell(do):cell(do)+sz]
        yield name, ty, data.decode('utf-16le', 'replace').rstrip('\0') if ty in (1, 2, 7) else data.hex()
root = struct.unpack_from('<I', d, 0x24)[0]
for a in sys.argv[2:]:
    o = root
    for part in [x for x in a.split('\\') if x]:
        n = [s for s in subs(o) if nk(s)[0].lower() == part.lower()]
        if not n: o = None; break
        o = n[0]
    print('==', a, '' if o is not None else '(none)')
    if o is None: continue
    for n, t, v in vals(o): print('   ', n, '=', v[:160])
    k = [nk(s)[0] for s in subs(o)]
    if k: print('    keys:', k)
