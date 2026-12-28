import sys,pefile
from capstone import *
f,names=sys.argv[1],sys.argv[2].split(',')
p=pefile.PE(f); b=p.OPTIONAL_HEADER.ImageBase; m={}
for i in getattr(p,'DIRECTORY_ENTRY_IMPORT',[]):
    for x in i.imports: m[x.address]=(x.name or b'#').decode()
if hasattr(p,'DIRECTORY_ENTRY_EXPORT'):
    for s in p.DIRECTORY_ENTRY_EXPORT.symbols:
        if s.name: m[b+s.address]=s.name.decode()
md=Cs(CS_ARCH_X86,CS_MODE_32); md.skipdata=True
for s in p.sections:
    if not s.Characteristics&0x20000000: continue
    L=list(md.disasm(s.get_data(),b+s.VirtualAddress))
    for k,i in enumerate(L):
        if i.mnemonic=='call':
            t=i.op_str.replace('dword ptr [','').rstrip(']')
            try: t=int(t,16)
            except ValueError: continue
            n=m.get(t)
            if n in names:
                print('----',n)
                for j in L[max(0,k-int(sys.argv[3])):k+2]: print('%x %s %s'%(j.address-b,j.mnemonic,j.op_str))
