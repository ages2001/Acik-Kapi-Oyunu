# kth.py TID... : scheduler fields of threads from the RAM image (NT 3.1: KTHREAD from its list entry; thrtop.c's state is what the kernel says)
import os,sys
s=open('/tmp/office/bin/tdump.py').read(); a=sys.argv[1:]; sys.argv=['x']; exec(s[:s.index("def where(a, m):")].replace("p.thr[K.u32(e + 0x158)] = (K.u32(e + 0x150), K.u32(e + 0x154))","p.thr[K.u32(e + 0x158)] = e"))
for p in P:
    for t,e in p.thr.items():
        if not t: continue
        tid=p.u32(t+0x24)
        if str(tid) in a:
            b=K.rd(e-0x1b0,0x240); w=struct.unpack('<%dI'%(len(b)//4),b); print('tid',tid,'teb %x entry %x'%(t,e))
            for i in range(0,len(w),8): print('  %4d: '%(i*4-0x1b0)+' '.join('%08x'%x for x in w[i:i+8]))
