#!/usr/bin/env python3
"""uvall.py CR3 : every libuv loop that a thread of the process works on, with its handles (RAM image as tdump, KEEP=1 MEM=...); pipes and TCP with their words.  by ages2001"""
import sys,struct,os
src=open('/tmp/office/bin/tdump.py').read(); A=sys.argv[1:]; sys.argv=['x']; exec(src[:src.index("def where(a, m):")])
p=[q for q in P if q.d==int(A[0],16)][0]; d=p.u32
T={1:'async',2:'check',3:'fs_event',4:'fs_poll',6:'idle',7:'PIPE',8:'poll',9:'prepare',10:'PROCESS',12:'TCP',13:'timer',14:'TTY',15:'UDP',16:'signal'}
F=[(0,'closing'),(1,'closed'),(2,'active'),(3,'ref'),(4,'internal'),(5,'endgame'),(6,'listening'),(7,'connection'),(8,'shutting'),(9,'shut'),(11,'read_eof'),(12,'reading'),(13,'bound'),(14,'readable'),(15,'writable'),(16,'read_pending'),(17,'sync_bypass'),(18,'zero_read'),(19,'emulate_iocp'),(20,'blocking_writes'),(21,'cancel_pending'),(24,'non_overlapped'),(25,'pipeserver')]
seen=set()
for teb in range(0x7ff40000,0x7fff0000,0x1000):
    hi=d(teb+4); lo=d(teb+8)
    if not hi or d(teb+0x18)!=teb or hi-lo>0x1000000: continue
    for a in range(max(lo,hi-0x10000),hi,4):
        L=d(a)
        if L<0x10000 or L&3 or L in seen or L>0x7f000000: continue
        h=d(L+8)
        if h<0x10000 or h&3 or d(h-0x10+4)!=L or d(h+4)!=L+8: continue
        seen.add(L); print('loop %08x (tid %d, stack %08x) active reqs %d'%(L,d(teb+0x24),a,d(L+0x10))); q=L+8; n=0
        while h!=q and n<60:
            b=h-0x10; ty=d(b+8); fl=d(b+0x2c); print('  %08x %-8s flags %08x %s'%(b,T.get(ty,ty),fl,' '.join(t for k,t in F if fl>>k&1)))
            if ty in (7,12): print('      '+' '.join('%x'%d(b+0x30+4*i) for i in range(40)))
            h=d(h); n+=1
