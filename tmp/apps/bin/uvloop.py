#!/usr/bin/env python3
"""uvloop.py CR3 RETVA : libuv's loop of a hanging Node/Electron process (NT 3.1 guest, RAM image /tmp/office/ram.bin): RETVA is the return
address of a call uv_run(loop, mode) on the main thread's stack.  Lists the handles that are left with their type and flags.  by ages2001"""
import sys,struct,os
src=open('/tmp/office/bin/tdump.py').read(); A=sys.argv[1:]; sys.argv=['x']; exec(src[:src.index("def where(a, m):")])
cr=int(A[0],16); ret=int(A[1],16); p=[q for q in P if q.d==cr][0]
T={0:'?',1:'async',2:'check',3:'fs_event',4:'fs_poll',5:'handle',6:'idle',7:'PIPE',8:'poll',9:'prepare',10:'PROCESS',11:'stream',12:'TCP',13:'timer',14:'TTY',15:'UDP',16:'signal'}
F=[(0,'closing'),(1,'closed'),(2,'active'),(3,'ref'),(4,'internal'),(5,'endgame_queued'),(6,'listening'),(7,'connection'),(8,'shutting'),(9,'shut'),(10,'read_partial?'),(11,'read_eof'),(12,'reading'),(13,'bound'),(14,'readable'),(15,'writable'),(16,'read_pending'),(17,'sync_bypass_iocp'),(18,'zero_read'),(19,'emulate_iocp'),(20,'blocking_writes'),(21,'cancellation_pending'),(24,'non_overlapped_pipe'),(25,'pipeserver')]
def d(a): return p.u32(a)
loop=None
for a in range(0x8bff000,0x8c00000,4):
    if d(a)==ret: loop=d(a+4); print('at %x: loop %08x mode %d'%(a,loop,d(a+8))); break
w=[d(loop+4*i) for i in range(24)]; print('loop:',' '.join('%08x'%x for x in w)); q=loop+8; h=w[2]; n=0
while h!=q and n<80:
    b=h-0x10; ty=d(b+8); fl=d(b+0x2c); print('%2d %08x %-8s close_cb %08x flags %08x %s'%(n,b,T.get(ty,ty),d(b+12),fl,' '.join(t for k,t in F if fl>>k&1)));
    if ty in (7,10,12): print('      '+' '.join('%08x'%d(b+0x30+4*i) for i in range(48)))
    h=d(h); n+=1
