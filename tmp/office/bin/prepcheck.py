#!/usr/bin/env python3
"""prepcheck.py IMAGE : prepared files of a guest volume against the originals REX keeps in _REX: pages of zeros where the original has data"""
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
def data(c,sz): return b''.join(rd(cl(x),C) for x in chain(c))[:sz]
def ents(d):
    o=[]
    for i in range(0,len(d),32):
        e=d[i:i+32]
        if e[0]==0: break
        if e[0]==0xe5 or e[11]&8 or e[0]==0x2e: continue
        nm=e[:8].decode('latin1').rstrip()+('.'+e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')
        o.append((nm.upper(),e[11],struct.unpack_from('<H',e,26)[0],struct.unpack_from('<I',e,28)[0],struct.unpack_from('<H',e,22)[0]))
    return o
n=bad=0
def walk(d,path):
    global n,bad
    E=ents(d); orig={}
    for nm,at,c,sz,tm in E:
        if at&16 and nm=='_REX':
            for n2,a2,c2,s2,t2 in ents(b''.join(rd(cl(x),C) for x in chain(c))):
                if not a2&16: orig[n2]=(c2,s2)
    for nm,at,c,sz,tm in E:
        if at&16:
            if nm!='_REX': walk(b''.join(rd(cl(x),C) for x in chain(c)),path+'/'+nm)
        elif nm in orig and orig[nm][1]>4096:
            a=data(c,sz); o=data(*orig[nm]); n+=1; Z=b'\0'*4096
            z=[i//4096 for i in range(0,min(len(a),len(o))&~4095,4096) if a[i:i+4096]==Z and o[i:i+4096]!=Z]
            if z: bad+=1; print('%s/%s size %d time %02d:%02d: %d pages lost, from %xh to %xh'%(path,nm,sz,tm>>11,tm>>5&63,len(z),z[0]*4096,z[-1]*4096+4096))
walk(rd(r0,root*32),'')
print(n,'prepared files looked at,',bad,'damaged')
