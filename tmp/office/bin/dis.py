#!/usr/bin/env python3
"""dis.py FILE START(hex VA or export name) [LEN] : disassembly with the names of exports / imports at call targets"""
import sys, pefile
from capstone import *
pe=pefile.PE(sys.argv[1]); base=pe.OPTIONAL_HEADER.ImageBase; n=int(sys.argv[3],0) if len(sys.argv)>3 else 0x200
ex={base+e.address:(e.name or b'#%d'%e.ordinal).decode() for e in getattr(pe,'DIRECTORY_ENTRY_EXPORT',type('x',(),{'symbols':[]})).symbols}
im={i.address:(i.name or b'#%d'%(i.ordinal or 0)).decode() for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[]) for i in d.imports}
rv={v:k for k,v in ex.items()}
a=rv[sys.argv[2]] if sys.argv[2] in rv else int(sys.argv[2],16)
md=Cs(CS_ARCH_X86,CS_MODE_32); md.skipdata=True
def nm(t):
    if t in ex: return ex[t]
    d=pe.get_data(t-base,6)
    if d[:2]==b'\xff\x25': return im.get(int.from_bytes(d[2:6],'little'),'')
    return ''
for i in md.disasm(pe.get_data(a-base,n),a):
    s=''
    if i.mnemonic in('call','jmp') and i.op_str.startswith('0x'): s=nm(int(i.op_str,16))
    elif '[0x' in i.op_str:
        try: s=im.get(int(i.op_str.split('[0x')[1].split(']')[0],16),'')
        except: pass
    print('%x  %s %s%s'%(i.address,i.mnemonic,i.op_str,'   ; '+s if s else ''))
