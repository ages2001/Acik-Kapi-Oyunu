#!/usr/bin/env python3
"""cabcheck.py CIMAGE HASHES : files of the guest's C: against the hashes of what the setup's cabinets hold (size -> md5)"""
import sys,struct,hashlib,pickle
H=pickle.load(open(sys.argv[2],'rb'))
f=open(sys.argv[1],'rb'); P=63*512
def rd(o,n): f.seek(P+o); return f.read(n)
b=rd(0,512); bps,spc,res,nf,root,tot,_,spf=struct.unpack_from('<HBHBHHBH',b,11); spc=spc or 256
fat=rd(res*bps,spf*bps); r0=(res+nf*spf)*bps; d0=r0+root*32; C=spc*bps
def chain(c):
    o=[]
    while 2<=c<0xfff0: o.append(c); c=struct.unpack_from('<H',fat,2*c)[0]
    return o
def cl(c): return d0+(c-2)*C
ok=bad=unk=0
def data(c,sz): return b''.join(rd(cl(x),C) for x in chain(c))[:sz]
def ents(d):
    o=[]
    for i in range(0,len(d),32):
        e=d[i:i+32]
        if e[0]==0: break
        if e[0]==0xe5 or e[11]&8 or e[0]==0x2e: continue
        nm=e[:8].decode('latin1').rstrip()+('.'+e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')
        o.append((nm,e[11],struct.unpack_from('<H',e,26)[0],struct.unpack_from('<I',e,28)[0]))
    return o
def walk(d,path):
    global ok,bad,unk
    E=ents(d); orig={}
    for nm,at,c,sz in E:
        if at&16 and nm.upper()=='_REX':
            for n2,a2,c2,s2 in ents(b''.join(rd(cl(x),C) for x in chain(c))): orig[n2.upper()]=(c2,s2)
    for nm,at,c,sz in E:
        if at&16:
            if nm.upper()!='_REX': walk(b''.join(rd(cl(x),C) for x in chain(c)),path+'/'+nm)
            continue
        pre=nm.upper() in orig
        if pre: c,sz=orig[nm.upper()]
        if sz not in H: unk+=1; continue
        t=data(c,sz); h=hashlib.md5(t).hexdigest()
        if h in H[sz]: ok+=1
        else:
            bad+=1; z=[k for k in range(0,sz,C) if sz-k>=4096 and not any(t[k:k+C])]
            print('DIFFERS %s/%s%s size %d (%d of that size in the cabinets) zero clusters %s'%(path,nm,' (original kept by REX)' if pre else '',sz,len(H[sz]),[x//C for x in z][:10]))
for nm,at,c,sz in ents(rd(r0,root*32)):
    if at&16 and nm.upper() in ('PROGRA~1','REXDATA'): walk(b''.join(rd(cl(x),C) for x in chain(c)),'/'+nm)
print('same',ok,'differ',bad,'not from the cabinets',unk)
