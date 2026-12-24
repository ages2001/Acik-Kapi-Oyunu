# dis.py FILE START LEN : disassembles a PE file at a virtual address, naming imports and wide strings (capstone)
import sys, pefile, struct
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
f, a, n = sys.argv[1], int(sys.argv[2], 16), int(sys.argv[3], 0); pe = pefile.PE(f); d = pe.get_memory_mapped_image(); b = pe.OPTIONAL_HEADER.ImageBase
imp = {i.address: '%s!%s' % (e.dll.decode(), (i.name or b'#%d' % (i.ordinal or 0)).decode()) for attr in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT') for e in getattr(pe, attr, []) for i in e.imports}
def note(v):
    if v in imp: return imp[v]
    o = v - b
    if 0 < o < len(d) - 8:
        w = bytes(d[o:o + 120]); s = ''
        for i in range(0, len(w) - 1, 2):
            c = w[i] | w[i + 1] << 8
            if 32 <= c < 127: s += chr(c)
            else: break
        if len(s) > 2 and w[1] == 0: return 'L"%s"' % s
        s = ''
        for c in w:
            if 32 <= c < 127: s += chr(c)
            else: break
        if len(s) > 4: return '"%s"' % s
    return ''
m = Cs(CS_ARCH_X86, CS_MODE_32)
import re
for i in m.disasm(bytes(d[a - b:a - b + n]), a):
    t = ' '.join(x for x in (note(int(h, 16)) for h in re.findall(r'0x([0-9a-f]{6,8})', i.op_str)) if x)
    print('%08x  %-7s %-40s %s' % (i.address, i.mnemonic, i.op_str, ('; ' + t) if t else ''))
