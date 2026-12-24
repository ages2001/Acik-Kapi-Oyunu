# iatcalls.py LO HI : every call through the import table of chrome.dll between two RVAs, with the constants pushed before
import struct,mmap,re,pefile,sys
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
F='/tmp/net/un/cft/chrome-win32/chrome.dll'; f=open(F,'rb'); m=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
p=pefile.PE(F,fast_load=True); p.parse_data_directories([1,13]); iat={}
for t in ('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
    for d in getattr(p,t,[]):
        for i in d.imports: iat[i.address]=i.name.decode() if i.name else '?'
s=p.sections[0]; lo,hi=int(sys.argv[1],16),int(sys.argv[2],16); b=m[lo-s.VirtualAddress+s.PointerToRawData:hi-s.VirtualAddress+s.PointerToRawData]
c=Cs(CS_ARCH_X86,CS_MODE_32); c.skipdata=True; I=list(c.disasm(b,lo))
for k,i in enumerate(I):
    g=re.search(r'\[0x([0-9a-f]+)\]',i.op_str)
    if g and int(g[1],16) in iat: print('%x %s %s   | %s'%(i.address,i.mnemonic,iat[int(g[1],16)],' ; '.join('%s %s'%(j.mnemonic,j.op_str) for j in I[max(0,k-3):k])))
