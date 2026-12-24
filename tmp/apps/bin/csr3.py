# csr.py : CSRSS's threads with raw stacks, resolved against its modules (MEM=, VM=)
import sys
src=open('/tmp/office/bin/tdump.py').read(); sys.argv=['tdump.py','CSRSS']
i=src.index('def where(a, m):'); exec(src[:i]); import re as _re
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
    print('threads of the process object:',len(p.thr),[hex(x) for x in p.thr][:60])
    for t in sorted(p.thr):
        hi,lo=p.u32(t+4),p.u32(t+8); pid,tid=p.u32(t+0x20),p.u32(t+0x24); ist=p.thr.get(t,(0,0))[0]; k=K.rd(ist-0x400,0x400) if ist else b''; fr=None
        if len(k)==0x400:
            q=struct.unpack('<256I',k)
            for i in range(251,8,-1):
                if q[i+1]==0x1b and q[i+4]==0x23 and q[i]<0x80000000: fr=(q[i],q[i+3]); break
        if not fr:
            print('teb %x tid %d no user frame; kernel stack %x'%(t,tid,p.thr[t][1]), ' '.join('%x'%x for x in struct.unpack('<40I',K.rd(p.thr[t][1],160).ljust(160,b'\0')) if 0x80100000<=x<0x801d0000)[:200]); continue
        blk=p.rd(fr[1],240); st=struct.unpack('<%dI'%(len(blk)//4),blk[:len(blk)//4*4]); print('tid',tid,'eip',w(fr[0]),'args',' '.join('%x'%x for x in st[1:6])); print('    ',' '.join(filter(None,(w(x) for x in st)))[:400])
