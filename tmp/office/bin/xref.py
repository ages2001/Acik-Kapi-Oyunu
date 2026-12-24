#!/usr/bin/env python3
"""xref.py FILE ADDR(hex) [CTX] : the calls / jumps / references to ADDR in a PE file with CTX instructions before them"""
import sys, struct, pefile
from capstone import *
fn=sys.argv[1]; t=int(sys.argv[2],16); ctx=int(sys.argv[3]) if len(sys.argv)>3 else 8
md=Cs(CS_ARCH_X86,CS_MODE_32); md.skipdata=True
pe=pefile.PE(fn,fast_load=True); base=pe.OPTIONAL_HEADER.ImageBase
for s in pe.sections:
    code=s.get_data(); va=base+s.VirtualAddress
    if s.Characteristics&0x20000000:
        for i in range(len(code)-5):
            if code[i] in(0xe8,0xe9) and (va+i+5+struct.unpack_from('<i',code,i+1)[0])&0xffffffff==t:
                for back in range(40,4,-1):          # find a start that decodes up to the call
                    if i-back<0: continue
                    l=list(md.disasm(code[i-back:i+5],va+i-back))
                    if l and l[-1].address==va+i and all(x.mnemonic!='.byte' for x in l): break
                print('%08x: '%(va+i)+' ; '.join((x.mnemonic+' '+x.op_str).strip() for x in l[-ctx:]))
    b=struct.pack('<I',t); i=code.find(b)
    while i>=0:
        print('%08x: reference (%s)'%(va+i,s.Name.rstrip(b'\0').decode())); i=code.find(b,i+1)
