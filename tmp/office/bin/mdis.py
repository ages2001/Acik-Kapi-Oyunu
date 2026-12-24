#!/usr/bin/env python3
"""mdis.py FILE VA LEN [FILE.base] : disassembly with imports (delay-loaded too), exports and texts named; keeps going over bad bytes"""
import re,sys,os,pickle
sys.path=[p for p in sys.path if p]
import pefile, capstone
f=sys.argv[1]; c=f+'.names'
pe=pefile.PE(f,fast_load=True); base=pe.OPTIONAL_HEADER.ImageBase
if os.path.exists(c): imp,ex=pickle.load(open(c,'rb'))
else:
    pe.parse_data_directories([0,1,13]); imp={}; ex={}
    for k in ('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
        for e in getattr(pe,k,[]):
            for i in e.imports: imp[i.address]=e.dll.decode()+'!'+(i.name or b'#%d'%(i.ordinal or 0)).decode()
    if hasattr(pe,'DIRECTORY_ENTRY_EXPORT'):
        for s in pe.DIRECTORY_ENTRY_EXPORT.symbols: ex[base+s.address]=(s.name or b'#%d'%s.ordinal).decode()
    pickle.dump((imp,ex),open(c,'wb'))
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); md.skipdata=True
def wz(va):
    try: d=pe.get_data(va-base,160)
    except Exception: return ''
    o=''
    for k in range(0,len(d)-1,2):
        c=d[k]|d[k+1]<<8
        if c==0: break
        if not (32<=c<127 or c in (9,10,13)): o=''; break
        o+=chr(c)
    if len(o)>2: return 'L'+repr(o)
    o=''
    for c in d:
        if c==0: break
        if not 32<=c<127: return ''
        o+=chr(c)
    return repr(o) if len(o)>3 else ''
va=int(sys.argv[2],16); n=int(sys.argv[3])
for ins in md.disasm(pe.get_data(va-base,n),va):
    t=''
    for m in re.finditer(r'0x([0-9a-f]{6,8})',ins.op_str):
        v=int(m[1],16)
        if v in imp: t+='  ; '+imp[v]
        elif v in ex: t+='  ; '+ex[v]
        elif ins.mnemonic!='call' and ins.mnemonic[0]!='j':
            z=wz(v)
            if z: t+='  ; '+z
    print('%x %s %s%s'%(ins.address,ins.mnemonic,ins.op_str,t))
