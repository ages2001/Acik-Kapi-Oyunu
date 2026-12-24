# which *W exports of Windows 95's DLLs are stubs (return an error at once)?
import sys,glob,os,pefile
from capstone import *
md=Cs(CS_ARCH_X86,CS_MODE_32)
res={}
for f in sorted(glob.glob('/tmp/os/95_*.dll')):
    p=pefile.PE(f,fast_load=True); p.parse_data_directories([0])
    if not hasattr(p,'DIRECTORY_ENTRY_EXPORT'): continue
    base=p.OPTIONAL_HEADER.ImageBase
    n=os.path.basename(f)[3:-4]
    for e in p.DIRECTORY_ENTRY_EXPORT.symbols:
        if not e.name: continue
        s=e.name.decode()
        if not s.endswith('W'): continue
        code=p.get_data(e.address,40)
        ins=[]
        for i in md.disasm(code,0):
            ins.append((i.mnemonic,i.op_str))
            if len(ins)>=6: break
        res[(n,s)]=ins
from collections import Counter
c=Counter()
for (n,s),ins in sorted(res.items()):
    t=' ; '.join(a+' '+b for a,b in ins[:3])
    stub=0
    if ins[0][0]=='xor' and ins[0][1]=='eax, eax' and ins[1][0]=='mov' and ins[1][1].startswith('cl,') and ins[2][0]=='jmp': stub=1
    elif ins[0][0]=='or' and ins[1][0]=='mov' and ins[1][1].startswith('cl,') and ins[2][0]=='jmp': stub=1
    elif ins[0][0]=='mov' and ins[0][1].startswith('cl,') and ins[1][0]=='jmp': stub=1
    elif ins[0][0]=='push' and 'x78' in t: stub=1
    res[(n,s)]=(stub,t)
    c[n,stub]+=1
print(c)
import pickle; pickle.dump(res,open('/tmp/os/wstubs.pkl','wb'))
if len(sys.argv)>1:
    for (n,s),(st,t) in sorted(res.items()):
        if not st: print(n,s,'|',t)
