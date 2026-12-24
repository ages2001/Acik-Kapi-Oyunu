"""imps.py FILE [NAME...] : import descriptors as they are on disk: each name with its INT entry, its IAT slot and what the slot holds"""
import pefile, sys, struct
p = pefile.PE(sys.argv[1], fast_load=True); pat = [x.lower() for x in sys.argv[2:]]
b = p.OPTIONAL_HEADER.ImageBase; d = p.OPTIONAL_HEADER.DATA_DIRECTORY[1]; r = d.VirtualAddress
print('import dir', hex(r), hex(d.Size), 'base', hex(b))
def s(rva): return p.get_string_at_rva(rva).decode('latin1')
while True:
    o, t, f, n, ft = struct.unpack('<5I', p.get_data(r, 20))
    if not n: break
    dll = s(n); k = 0; src = o or ft; out = []
    while True:
        v = p.get_dword_at_rva(src + 4 * k)
        if not v: break
        nm = '#%d' % (v & 0xffff) if v & 0x80000000 else s(v + 2)
        w = p.get_dword_at_rva(ft + 4 * k)
        try: wn = '#%d' % (w & 0xffff) if w & 0x80000000 else s(w + 2)
        except Exception: wn = '?' + hex(w)
        out.append((nm, b + ft + 4 * k, wn)); k += 1
    if not pat: print(dll, 'desc', hex(r), 'INT', hex(o), 'IAT', hex(b + ft), 'n', len(out), ' '.join(x[0] for x in out[:6]))
    else:
        for x in out:
            if any(q in x[0].lower() or q in ('%x' % x[1]) for q in pat): print('%-14s %-40s slot %08x holds %s' % (dll, *x))
    r += 20
