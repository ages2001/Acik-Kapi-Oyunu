import sys,pefile
from capstone import *
f,a,n=sys.argv[1],int(sys.argv[2],16),int(sys.argv[3],16)
p=pefile.PE(f,fast_load=True); p.parse_data_directories([1,0]); b=p.OPTIONAL_HEADER.ImageBase; m={}
for i in getattr(p,'DIRECTORY_ENTRY_IMPORT',[]):
    for x in i.imports: m[x.address]=(x.name or b'#%d'%x.ordinal).decode()
c=p.get_data(a,n)
for i in Cs(CS_ARCH_X86,CS_MODE_32).disasm(c,a+b):
    s=''
    for k,v in m.items():
        if '0x%x'%k in i.op_str: s=' ; '+v
    print('%x: %s %s%s'%(i.address-b,i.mnemonic,i.op_str.replace('0x',''),s))
