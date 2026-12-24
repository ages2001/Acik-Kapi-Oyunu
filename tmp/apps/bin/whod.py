import os,sys
s=open('/tmp/apps/bin/htab4.py').read(); s=s[:s.index("T=0xf6b96000")]; exec(s)
seen=set(); want=[int(x) for x in sys.argv[1:]]
for p in P:
    tebs=[v for v in range(0x7ff00000,0x7ffff000,0x1000) if p.v2p(v) is not None and p.u32(v+0x18)==v]
    if not tebs: continue
    pid=p.u32(tebs[-1]+0x20)
    if pid in seen or pid not in want: continue
    seen.add(pid); peb=p.u32(tebs[-1]+0x30); pp=p.u32(peb+0x10); v=p.u32(0x771c9cd0)
    q=struct.unpack('<16I',p.rd(pp,64).ljust(64,b'\0')); print('pid',pid,'sem %x'%v,'params:',' '.join('%x'%z for z in q[:12]))
    h=p.u32(peb+0xc)+0xc; e=p.u32(h); k=0; L=[]
    while e and e!=h and k<200:
        ws=struct.unpack('<20I',p.rd(e,80).ljust(80,b'\0')); nm=p.ustr(e+0x2c); L.append((nm,ws))
        e=ws[0]; k+=1
    for i,(nm,ws) in enumerate(L):
        if v in ws[12:]: print('   #%d of %d %s holds it in field %x'%(i,len(L),nm,4*ws.index(v)))
    print('   order: '+' '.join('%s:%x'%(nm,ws[16]) for nm,ws in L[:14]))
