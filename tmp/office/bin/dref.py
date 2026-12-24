#!/usr/bin/env python3
"""dref.py FILE DLL NAME|#ORD [N] : where a (delay-)imported function is used - the code round each call through its slot or thunk"""
import pefile, sys
from capstone import *
f, dll, want = sys.argv[1:4]; N = int(sys.argv[4]) if len(sys.argv) > 4 else 24
pe = pefile.PE(f, fast_load=True); pe.parse_data_directories([1, 13]); b = pe.OPTIONAL_HEADER.ImageBase; im = {}; slots = []
for a in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT'):
    for d in getattr(pe, a, []):
        for i in d.imports:
            n = i.name.decode() if i.name else '#%d' % i.ordinal; im[i.address] = d.dll.decode() + '!' + n
            if d.dll.decode().lower() == dll.lower() and n == want: slots.append(i.address)
print('slot', [hex(x) for x in slots]); md = Cs(CS_ARCH_X86, CS_MODE_32); md.skipdata = True
def show(L, k):
    for j in L[max(0, k - N):k + 8]:
        t = ''
        for a, n in im.items():
            if hex(a) in j.op_str: t = '   ; ' + n
        print('%x  %s %s%s' % (j.address, j.mnemonic, j.op_str, t))
    print('--')
for s in pe.sections:
    if not s.Characteristics & 0x20000000: continue
    L = list(md.disasm(s.get_data(), b + s.VirtualAddress))
    for k, i in enumerate(L):
        if any(hex(x) in i.op_str for x in slots) and i.mnemonic in ('call', 'jmp', 'mov'): show(L, k)
