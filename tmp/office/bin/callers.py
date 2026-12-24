#!/usr/bin/env python3
"""callers.py FILE ADDR [BEFORE AFTER] : the code round each call of ADDR, with import and string names"""
import pefile, sys, re
from capstone import *
f, t = sys.argv[1], int(sys.argv[2], 16); B = int(sys.argv[3]) if len(sys.argv) > 3 else 30; A = int(sys.argv[4]) if len(sys.argv) > 4 else 20
pe = pefile.PE(f, fast_load=True); pe.parse_data_directories([1, 13]); b = pe.OPTIONAL_HEADER.ImageBase; im = {}
for a in ('DIRECTORY_ENTRY_IMPORT', 'DIRECTORY_ENTRY_DELAY_IMPORT'):
    for d in getattr(pe, a, []):
        for i in d.imports: im[i.address] = d.dll.decode() + '!' + (i.name.decode() if i.name else '#%d' % i.ordinal)
size = pe.OPTIONAL_HEADER.SizeOfImage
def text(v):
    if not b <= v < b + size: return ''
    d = pe.get_data(v - b, 160)
    if len(d) > 4 and 32 <= d[0] < 127 and d[1] == 0 and 32 <= d[2] < 127: return ' L"' + d.decode('utf-16-le', 'replace').split('\0')[0][:70] + '"'
    if len(d) > 4 and all(32 <= c < 127 for c in d[:4]): return ' "' + d.split(b'\0')[0].decode('latin1')[:70] + '"'
    return ''
md = Cs(CS_ARCH_X86, CS_MODE_32); md.skipdata = True; thunk = {}
for s in pe.sections:
    if not s.Characteristics & 0x20000000: continue
    L = list(md.disasm(s.get_data(), b + s.VirtualAddress))
    for i in L:
        m = re.match(r'dword ptr \[(0x[0-9a-f]+)\]$', i.op_str)
        if i.mnemonic == 'jmp' and m and int(m[1], 16) in im: thunk[i.address] = im[int(m[1], 16)]
    for k, i in enumerate(L):
        if i.mnemonic == 'call' and i.op_str == hex(t):
            for j in L[max(0, k - B):k + A]:
                n = ''
                for h in re.findall(r'0x[0-9a-f]{6,8}', j.op_str):
                    v = int(h, 16); n += (' ; ' + im[v]) if v in im else (' ; ' + thunk[v]) if v in thunk else text(v)
                print('%s%x  %s %s%s' % ('>' if j is i else ' ', j.address, j.mnemonic, j.op_str, n))
            print('--')
