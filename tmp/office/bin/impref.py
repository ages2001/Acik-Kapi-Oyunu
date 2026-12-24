#!/usr/bin/env python3
"""impref.py FILE NAME... : where a PE image calls an imported function (direct FF15 / mov reg,[iat]), with the instructions before each place"""
import sys, pefile, re, struct
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
pe = pefile.PE(sys.argv[1], fast_load=True); pe.parse_data_directories([1, 13]); base = pe.OPTIONAL_HEADER.ImageBase
im = {}
for d in list(getattr(pe, 'DIRECTORY_ENTRY_IMPORT', [])) + list(getattr(pe, 'DIRECTORY_ENTRY_DELAY_IMPORT', [])):
    for i in d.imports: im.setdefault((i.name or b'#%d' % (i.ordinal or 0)).decode(), []).append(i.address)
t = pe.sections[0]; b = t.get_data(); va = base + t.VirtualAddress; N = int(__import__('os').environ.get('N', '24'))
md = Cs(CS_ARCH_X86, CS_MODE_32); md.skipdata = True
for n in sys.argv[2:]:
    for a in im.get(n, []):
        pat = struct.pack('<I', a); k = -1; c = 0
        while True:
            k = b.find(pat, k + 1)
            if k < 0: break
            if b[k-2:k] not in (b'\xff\x15', b'\x8b\x35', b'\x8b\x3d', b'\x8b\x1d', b'\x8b\x0d', b'\x8b\x15', b'\x8b\x2d') and b[k-1:k] != b'\xa1': continue
            c += 1; s = k - 2 - N; L = [i for i in md.disasm(b[s:k + 4 + 16], va + s)]
            print('%s at %x: %s' % (n, va + k - 2, ' | '.join('%s %s' % (i.mnemonic, i.op_str) for i in L[-10:])))
        if not c: print(n, 'no direct reference; slot %x' % a)
