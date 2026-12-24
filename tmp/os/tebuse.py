"""for one DLL: how the 'no field' loads go on, and loads whose field set mixes +34 with others"""
import sys, pefile, re, collections
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import *
md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True
tot=collections.Counter()
for f in sys.argv[1:]:
    p = pefile.PE(f, fast_load=True); b = p.OPTIONAL_HEADER.ImageBase
    shown=0
    for s in p.sections:
        if not s.Characteristics & 0x20000000: continue
        d = s.get_data(); va = b + s.VirtualAddress
        for x in re.finditer(rb'\x64(\xa1|\x8b[\x05\x0d\x15\x1d\x2d\x35\x3d])\x18\0\0\0', d):
            o = x.start(); L = list(md.disasm(d[o:o+90], va + o)); r = L[0].operands[0].reg; F=[]; end='?'
            for j in L[1:16]:
                for k in j.operands:
                    if k.type == X86_OP_MEM and k.mem.base == r: F.append('%x'%k.mem.disp if not k.mem.index else 'idx')
                w = j.operands and j.operands[0].type == X86_OP_REG and j.operands[0].reg == r and j.mnemonic in ('mov','pop','lea','xor','movzx')
                if w: end='over'; break
                if j.group(2) and r in (X86_REG_EAX, X86_REG_ECX, X86_REG_EDX): end='call'; break
                if j.mnemonic in ('ret','jmp'): end=j.mnemonic; break
            key=','.join(sorted(set(F)))
            tot[(key,end)]+=1
            if (not F or ('34' in F and len(set(F))>1)) and shown<4:
                shown+=1; print(f.split('/')[-1], ' | '.join('%s %s'%(j.mnemonic,j.op_str) for j in L[:8]))
print(tot)
