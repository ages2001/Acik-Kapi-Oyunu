#!/usr/bin/env python3
"""kref.py FILE HEXFILEOFFSET : table entry in a kernel image that points to the string at this file offset, and code that uses the variable behind it"""
import sys, struct, pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
pe = pefile.PE(sys.argv[1], fast_load=True); base = pe.OPTIONAL_HEADER.ImageBase; o = int(sys.argv[2], 16); va = base + pe.get_rva_from_offset(o); b = pe.__data__[:]
print('image base %x, string at %x' % (base, va)); pat = struct.pack('<I', va); i = -1
md = Cs(CS_ARCH_X86, CS_MODE_32); md.skipdata = True
ex = {}
pe.parse_data_directories([0]); 
for e in pe.DIRECTORY_ENTRY_EXPORT.symbols: ex[base + e.address] = (e.name or b'#').decode()
def near(a):
    k = [x for x in ex if x <= a]; m = max(k) if k else 0; return '%s+%x' % (ex.get(m), a - m)
while True:
    i = b.find(pat, i + 1)
    if i < 0: break
    rva = pe.get_rva_from_offset(i); row = struct.unpack_from('<6I', b, i - 4); print('referenced at %x: %s' % (base + rva, ' '.join('%08x' % x for x in row)))
    var = struct.unpack_from('<I', b, i + 4)[0]; p2 = struct.pack('<I', var); j = -1; print('variable %x' % var)
    while True:
        j = b.find(p2, j + 1)
        if j < 0: break
        a = base + pe.get_rva_from_offset(j)
        if j == i + 4: continue
        s = max(0, j - 14); L = list(md.disasm(b[s:j + 40], a - 14)); print('  used at %x (%s):' % (a, near(a))); [print('      %x %s %s' % (x.address, x.mnemonic, x.op_str)) for x in L[:16]]
