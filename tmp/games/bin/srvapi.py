"""srvapi.py WINSRV.DLL NUMBER.. : the server side of USER32 calls of NT 3.x (number = the low word of the API number the client writes)"""
import pefile, sys, struct
from capstone import *
p=pefile.PE(sys.argv[1],fast_load=True); p.parse_data_directories([0,1]); base=p.OPTIONAL_HEADER.ImageBase
ex={(e.name or b'').decode():e.address for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
imp={i.address:(i.name or b'?').decode() for d in p.DIRECTORY_ENTRY_IMPORT for i in d.imports}
m=Cs(CS_ARCH_X86,CS_MODE_32)
def dis(a,mx=90,stop=True):
    r=[];n=0
    for i in m.disasm(p.get_data(a-base,1500),a):
        t=i.op_str
        for k,v in imp.items():
            if hex(k) in t: t+='  ; '+v
        r.append('%x %s %s'%(i.address,i.mnemonic,t)); n+=1
        if (stop and i.mnemonic.startswith('ret')) or n>mx: break
    return r
init=base+ex['UserServerDllInitialization']
tabs=[]
for l in dis(init,200,False):
    if 'mov dword ptr' in l and l.split(', ')[-1].startswith('0x'):
        v=int(l.split(', ')[-1],16)
        if base<v<base+p.OPTIONAL_HEADER.SizeOfImage: tabs.append((l,v))
for l,v in tabs[:12]: print(l)
def dw(a): return struct.unpack('<I',p.get_data(a-base,4))[0]
for l,v in tabs:
    try:
        x=[dw(v+4*k) for k in range(4)]
    except Exception: continue
    if all(base+0x1000<=y<base+p.OPTIONAL_HEADER.SizeOfImage for y in x):
        for a in sys.argv[2:]:
            f=dw(v+4*int(a,16)); print('--- table %x entry %s -> %x'%(v,a,f)); print('\n'.join(dis(f)))
        break
