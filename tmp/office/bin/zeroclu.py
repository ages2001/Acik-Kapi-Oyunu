#!/usr/bin/env python3
"""zeroclu.py IMAGE [STARTDIR] : files of a FAT16 volume that have clusters of nothing but zeros (partition at sector 63)"""
import sys,struct
f=open(sys.argv[1],'rb'); P=63*512
def rd(o,n): f.seek(P+o); return f.read(n)
b=rd(0,512); bps,spc,res,nf,root,tot,_,spf=struct.unpack_from('<HBHBHHBH',b,11); spc=spc or 256
fat=rd(res*bps,spf*bps); r0=(res+nf*spf)*bps; d0=r0+root*32; C=spc*bps
def chain(c):
    o=[]
    while 2<=c<0xfff0: o.append(c); c=struct.unpack_from('<H',fat,2*c)[0]
    return o
def cl(c): return d0+(c-2)*C
nfile=0; tz=0
def walk(d,path):
    global nfile,tz
    for i in range(0,len(d),32):
        e=d[i:i+32]
        if e[0]==0: break
        if e[0]==0xe5 or e[11]&8 or e[0]==0x2e: continue
        nm=e[:8].decode('latin1').rstrip()+('.'+e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')
        c=struct.unpack_from('<H',e,26)[0]; sz=struct.unpack_from('<I',e,28)[0]
        if e[11]&16: walk(b''.join(rd(cl(x),C) for x in chain(c)),path+'/'+nm); continue
        nfile+=1; ch=chain(c); z=[]
        for k,x in enumerate(ch):
            n=min(C,sz-k*C)
            if n<=0: break
            t=rd(cl(x),n)
            if n>=4096 and not any(t): z.append(k)
        if z:
            tz+=len(z); tm=struct.unpack_from('<HH',e,22)
            print('%s/%s size %d: %d of %d clusters zero: %s  (%02d:%02d)'%(path,nm,sz,len(z),len(ch),z[:8],tm[0]>>11,tm[0]>>5&63))
walk(rd(r0,root*32),'')
print(nfile,'files, zero clusters',tz)
