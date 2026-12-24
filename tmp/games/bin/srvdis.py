"""srvdis.py FILE ADDR [N] : disassembly at an address, imports named"""
import pefile, sys
from capstone import *
p=pefile.PE(sys.argv[1],fast_load=True); p.parse_data_directories([1]); base=p.OPTIONAL_HEADER.ImageBase
imp={i.address:(i.name or b'?').decode() for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports}
m=Cs(CS_ARCH_X86,CS_MODE_32); a=int(sys.argv[2],16); mx=int(sys.argv[3]) if len(sys.argv)>3 else 60; n=0
for i in m.disasm(p.get_data(a-base,3000),a):
    t=i.op_str
    for k,v in imp.items():
        if hex(k) in t: t+='  ; '+v
    print('%x %s %s'%(i.address,i.mnemonic,t)); n+=1
    if n>=mx or (len(sys.argv)<=3 and i.mnemonic.startswith('ret')): break
