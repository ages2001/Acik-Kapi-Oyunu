#!/usr/bin/env python3
"""callsto.py FILE VA [BEFORE AFTER] : places that call (E8) or jump to an address, with the code around (fast: byte search)"""
import sys, struct, pefile
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
pe = pefile.PE(sys.argv[1], fast_load=True); pe.parse_data_directories([1, 13]); base = pe.OPTIONAL_HEADER.ImageBase; want = int(sys.argv[2], 16); B = int(sys.argv[3]) if len(sys.argv) > 3 else 60; A = int(sys.argv[4]) if len(sys.argv) > 4 else 60
im = {}
for d in list(getattr(pe, 'DIRECTORY_ENTRY_IMPORT', [])) + list(getattr(pe, 'DIRECTORY_ENTRY_DELAY_IMPORT', [])):
    for i in d.imports: im[i.address] = d.dll.decode().split('.')[0] + '!' + (i.name or b'#%d' % (i.ordinal or 0)).decode()
md = Cs(CS_ARCH_X86, CS_MODE_32); md.skipdata = True
for s in pe.sections:
    if not s.Characteristics & 0x20000000: continue
    b = s.get_data(); va = base + s.VirtualAddress; k = -1
    while True:
        k = b.find(b'\xe8', k + 1)
        if k < 0 or k + 5 > len(b): break
        if (va + k + 5 + struct.unpack_from('<i', b, k + 1)[0]) & 0xffffffff != want: continue
        print('called at %x' % (va + k))
        for st in range(max(0, k - B), max(0, k - B) + 16):       # a start that decodes onto the call
            L = list(md.disasm(b[st:k + A], va + st))
            if any(x.address == va + k and x.mnemonic == 'call' for x in L): break
        for x in L:
            t = ''
            if '[0x' in x.op_str:
                try: t = im.get(int(x.op_str.split('[0x')[1].split(']')[0], 16), '')
                except ValueError: pass
            print('   %x %s %s %s' % (x.address, x.mnemonic, x.op_str, t))
