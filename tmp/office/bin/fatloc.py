#!/usr/bin/env python3
"""fatloc.py IMAGE GUESTPATH(8.3) : each cluster of a file: place in the image, hole or data, all zero or not (FAT16, partition at sector 63)"""
import sys,os,struct
f=open(sys.argv[1],'rb'); fd=f.fileno(); P=63*512
def rd(o,n): f.seek(P+o); return f.read(n)
b=rd(0,512); bps,spc,res,nf,root,tot,_,spf=struct.unpack_from('<HBHBHHBH',b,11); tot=tot or struct.unpack_from('<I',b,32)[0]
spc=spc or 256
fat=rd(res*bps,spf*bps); r0=(res+nf*spf)*bps; d0=r0+root*32; C=spc*bps
def chain(c):
    o=[]
    while 2<=c<0xfff0: o.append(c); c=struct.unpack_from('<H',fat,2*c)[0]
    return o
def cl(c): return d0+(c-2)*C
def ent(d,n):
    for i in range(0,len(d),32):
        e=d[i:i+32]
        if e[0]==0: return None
        if e[0]==0xe5 or e[11]==15: continue
        nm=e[:8].decode('latin1').rstrip()+('.'+e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')
        if nm.upper()==n.upper(): return e
d=rd(r0,root*32); parts=sys.argv[2].replace('\\','/').split('/'); parts=parts[1:] if ':' in parts[0] else parts
for i,n in enumerate(parts):
    e=ent(d,n)
    if not e: sys.exit('not found '+n)
    c=struct.unpack_from('<H',e,26)[0]; sz=struct.unpack_from('<I',e,28)[0]
    if i<len(parts)-1: d=b''.join(rd(cl(x),C) for x in chain(c))
ch=chain(c); print('size',sz,'clusters',len(ch),'of',C)
if len(sys.argv)>3: lim=int(sys.argv[3])
else: lim=12
for k,x in enumerate(ch):
    o=P+cl(x); z=not any(rd(cl(x),C)); dt=os.lseek(fd,o,os.SEEK_DATA) if True else 0
    try: hole=os.lseek(fd,o,os.SEEK_HOLE)==o
    except OSError: hole='?'
    if z or hole or k<lim: print(k,'offset %x'%(k*C),'cluster',x,'image %x'%o,'ZERO' if z else '','HOLE' if hole else '')
