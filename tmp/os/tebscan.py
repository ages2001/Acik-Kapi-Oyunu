"""tebscan.py FILES : accesses to thread-block fields through fs: or a register loaded from fs:[18h] (x86)"""
import sys, pefile, re, collections
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import *
md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True
for f in sys.argv[1:]:
    p = pefile.PE(f, fast_load=True); b = p.OPTIONAL_HEADER.ImageBase
    if p.FILE_HEADER.Machine != 0x14c: continue
    c = collections.Counter(); ex = {}
    for s in p.sections:
        if not s.Characteristics & 0x20000000: continue
        d = s.get_data(); va = b + s.VirtualAddress
        for x in re.finditer(rb'\x64[\xa1\x8b\x89\xa3\xff\x83\xc7\x39\x3b]', d):
            o = x.start(); L = list(md.disasm(d[o:o+80], va + o))
            if not L: continue
            i = L[0]; m = [k for k in i.operands if k.type == X86_OP_MEM and k.mem.segment == X86_REG_FS]
            if not m or m[0].mem.base or m[0].mem.index: continue
            off = m[0].mem.disp
            if off > 0x1000 or off < 0: continue
            if off != 0x18: c['fs:%x' % off] += 1; ex.setdefault('fs:%x' % off, hex(i.address)); continue
            r = i.operands[0].reg; n = 0; hit = 0
            for j in L[1:14]:
                mm = [k for k in j.operands if k.type == X86_OP_MEM and k.mem.base == r and not k.mem.index]
                if mm: q = 'teb+%x' % mm[0].mem.disp; c[q] += 1; ex.setdefault(q, hex(i.address)); hit = 1
                if j.id and j.operands and j.operands[0].type == X86_OP_REG and j.operands[0].reg == r and j.mnemonic in ('mov','pop','lea','xor','movzx'): break
                if j.group(CS_GRP_CALL if False else 2) and r in (X86_REG_EAX, X86_REG_ECX, X86_REG_EDX): break
                if j.mnemonic in ('ret','jmp'): break
            if not hit: c['teb (no field)'] += 1; ex.setdefault('teb (no field)', hex(i.address))
    k = {a: n for a, n in c.items() if a not in ('fs:0',)}
    print('%-22s %s' % (f.split('/')[-1], '  '.join('%s x%d@%s' % (a, n, ex[a]) for a, n in sorted(k.items()))))
