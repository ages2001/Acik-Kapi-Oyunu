#!/usr/bin/env python3
"""killers.py FILE... : calls of TerminateProcess / ExitProcess in PE files with the constant pushed before them"""
import sys, struct, pefile
from capstone import *
md=Cs(CS_ARCH_X86,CS_MODE_32); md.skipdata=True
for fn in sys.argv[1:]:
    try: pe=pefile.PE(fn,fast_load=True); pe.parse_data_directories(directories=[1,13])
    except Exception as e: print(fn,e); continue
    base=pe.OPTIONAL_HEADER.ImageBase; iat={}
    for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[]):
        for i in d.imports:
            if i.name and i.name in(b'TerminateProcess',b'ExitProcess',b'NtTerminateProcess'): iat[i.address]=i.name.decode()
    if not iat: print(fn.split('/')[-1],'no import'); continue
    for s in pe.sections:
        if not s.Characteristics&0x20000000: continue
        code=s.get_data(); va=base+s.VirtualAddress; last=[]
        for ins in md.disasm(code,va):
            hit=None
            if ins.mnemonic in('call','jmp','mov') and '[0x' in ins.op_str:
                try: a=int(ins.op_str.split('[0x')[1].split(']')[0],16)
                except: a=0
                hit=iat.get(a)
            if hit: print(fn.split('/')[-1],'%x'%ins.address,ins.mnemonic,hit,'|',' ; '.join(last[-6:]))
            last.append(ins.mnemonic+' '+ins.op_str); last=last[-8:]
