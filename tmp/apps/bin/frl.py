import os,sys
s=open('/tmp/apps/bin/htab4.py').read(); s=s[:s.index("T=0xf6b96000")]; exec(s)
seen=set()
for p in P:
    tebs=[v for v in range(0x7ff00000,0x7ffff000,0x1000) if p.v2p(v) is not None and p.u32(v+0x18)==v]
    if not tebs: continue
    pid=p.u32(tebs[-1]+0x20)
    if pid in seen: continue
    seen.add(pid)
    for a in findall(struct.pack('<I',p.d),kp):
        h=a-0x18; e=K.u32(h)
        if e<0x80000000 or K.u32(e+4)!=h: continue
        ot=K.u32(h+0x12c)
        if K.u32(ot)!=0x58: continue
        o=w(ot,22); T=o[21]; n=o[16]; f=o[20]; used=[]; dup=0
        fl=[]; x=f&~1; vis=set(); end=''
        while x:
            i=(x-T)//16
            if x in vis: end='LOOP at %x'%((i+1)*4); break
            vis.add(x)
            if not 0<=i<n: end='OUT %x'%x; break
            v=K.u32(x); fl.append((i+1)*4)
            if not v&1: end='USED in list %x'%((i+1)*4); break
            x=v&~7 if v>1 else 0
        us=sum(1 for i in range(n) if not K.u32(T+16*i)&1 and K.u32(T+16*i))
        cs=p.u32(0x771c9cd0)
        ent=w(T+16*(cs//4-1),4) if cs else (0,)*4
        print('pid %d entries %d used %d free list %d %s head %s; sem %x entry %s'%(pid,n,us,len(fl),end,' '.join('%x'%z for z in fl[:6]),cs,' '.join('%08x'%z for z in ent)))
