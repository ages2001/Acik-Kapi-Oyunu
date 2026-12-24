# prio.py DIRBASE : bytes of KTHREAD around the scheduling fields of each thread of a process (NT 3.1)
import sys,os
AA=sys.argv[1:]; src=open('/tmp/office/bin/tdump.py').read(); sys.argv=['tdump.py']; i=src.index('def where(a, m):'); s=src[:i].replace("p.thr[K.u32(e + 0x158)] = (K.u32(e + 0x150), K.u32(e + 0x154))","p.thr[K.u32(e + 0x158)] = (K.u32(e + 0x150), K.u32(e + 0x154), e)")
exec(s)
for p in P:
    if AA and '%08x'%p.d not in AA: continue
    tb=[v for v in p.thr if v]
    if not tb: continue
    print('== %08x'%p.d,len(tb))
    for t in tb:
        tid=p.u32(t+0x24); e=p.thr[t][2]; b=K.rd(e-0x1c0,0x380)
        if len(b)<0x380: continue
        print(tid,' '.join('%x:%d'%(k-0x1c0,b[k]) for k in range(0,0x380) if 4<=b[k]<=15 and False), b[0x1c0+0x15c:0x1c0+0x1a0].hex(' ',4), '|', b[0x1c0-0x40:0x1c0].hex(' ',4))
