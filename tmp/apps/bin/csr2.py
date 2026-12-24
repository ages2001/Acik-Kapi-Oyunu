# csr.py : CSRSS's threads with raw stacks, resolved against its modules (MEM=, VM=)
import sys
src=open('/tmp/office/bin/tdump.py').read(); sys.argv=['tdump.py','CSRSS']
i=src.index('def where(a, m):'); exec(src[:i])
import pefile,glob,os
for p in P:
    tebs=[v for v in range(0x7ff00000,0x7ffff000,0x1000) if p.v2p(v) is not None and p.u32(v+0x18)==v]
    if not tebs: continue
    peb=p.u32(tebs[-1]+0x30)
    m=p.mods(peb) if p.u32(peb+0xc) else []
    if not any('winsrv' in x[2].lower() for x in m): continue
    print(' '.join('%s=%x'%(x[2],x[0]) for x in m)[:900])
    def w(a):
        for b,s,n in m:
            if b<=a<b+s: return '%s+%x'%(n,a-b)
        if 0x771a0000<=a<0x771ea000: return 'ntdll+%x'%(a-0x771a0000)
        return None
    CS=[]
    for b,z,n in m+[(0x771a0000,0x4a000,'ntdll')]:
        for pg in range(b,b+z,4096):
            d=p.rd(pg,4096)
            if len(d)<4096: continue
            q=struct.unpack('<1024I',d)
            for i in range(4,1023):
                if q[i]==0x13b4 and 0<q[i-3]<100000 and q[i-1]<5000: CS.append((n,hex(pg+4*(i-4)),q[i-4:i+1]))
    print('sections with that semaphore',CS[:8])
    for t in tebs:
        hi,lo=p.u32(t+4),p.u32(t+8); pid,tid=p.u32(t+0x20),p.u32(t+0x24); ist=p.thr.get(t,(0,0))[0]; k=K.rd(ist-0x400,0x400) if ist else b''; fr=None
        if len(k)==0x400:
            q=struct.unpack('<256I',k)
            for i in range(251,8,-1):
                if q[i+1]==0x1b and q[i+4]==0x23 and q[i]<0x80000000: fr=(q[i],q[i+3]); break
        if not fr: print('tid %x no frame'%tid); continue
        blk=p.rd(fr[1],240); st=struct.unpack('<%dI'%(len(blk)//4),blk[:len(blk)//4*4]); print('tid',tid,'eip',w(fr[0]),'args',' '.join('%x'%x for x in st[1:6])); print('    ',' '.join(filter(None,(w(x) for x in st)))[:300]); print('    raw',' '.join('%x'%x for x in st[:34])) if tid in (12,17) else None
