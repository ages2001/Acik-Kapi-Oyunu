# ddsec.py [GD GN GHI] : the DIB sections REXSHIM keeps in the EXCEL / WINWORD process (from the guest's RAM), and its free address space
import sys,struct,collections
src=open('/tmp/office/bin/tdump.py').read(); a=sys.argv[1:]; sys.argv=['tdump.py']
exec(src[:src.index('# kernel map of the first process')])
import os
GD,GN,GH=[int(x,16) for x in (a+['3c1c8540','3c205d4c','3c205d50'])[:3]] if len(a)<3 else [int(x,16) for x in a[:3]]
SZ=int(os.environ.get('SZ','180'))
for p in P:
    tebs=[v for v in range(0x7ff00000,0x7ffff000,0x1000) if p.v2p(v) is not None and p.u32(v+0x18)==v]
    if not tebs: continue
    m=p.mods(p.u32(tebs[-1]+0x30)); ex=[x[2] for x in m if x[2].upper().endswith('.EXE')]
    if not any(x[2].upper()=='REXSHIM.DLL' for x in m): continue
    print('process',ex,'modules',len(m))
    n=p.u32(GN); hi=p.u32(GH); print('  sections in use',n,'highest',hi)
    if n<20: continue
    c=collections.Counter(); tot=0
    for i in range(hi):
        r=p.rd(GD+i*SZ,SZ)
        if len(r)<SZ: continue
        v=struct.unpack('<%dI'%(SZ//4),r)
        if v[0]: c[tuple(v[k] for k in range(1,12) if v[k]<5000)]+=1
    for k,x in c.most_common(25): print('  ',x,k)
