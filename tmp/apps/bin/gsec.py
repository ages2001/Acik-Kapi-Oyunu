import os,sys
s=open('/tmp/apps/bin/htab4.py').read()
s=s[:s.index("T=0xf6b96000")]
exec(s)
seen=set()
for p in P:
    tebs=[v for v in range(0x7ff00000,0x7ffff000,0x1000) if p.v2p(v) is not None and p.u32(v+0x18)==v]
    if not tebs: continue
    pid=p.u32(tebs[-1]+0x20)
    if pid in seen: continue
    seen.add(pid)
    cs=struct.unpack('<6I',p.rd(0x771c9cc0,24).ljust(24,b'\0'))
    # handle table through EPROCESS
    tab=cnt=0
    for a in findall(struct.pack('<I',p.d),kp):
        h=a-0x18; e=K.u32(h)
        if e<0x80000000 or K.u32(e+4)!=h: continue
        ot=K.u32(h+0x12c-0) ; 
        for off in (0x12c,0x128,0x130):
            ot=K.u32(h+off)
            if K.u32(ot)==0x58 and K.u32(ot+12)==pid: tab=K.u32(ot+21*4); cnt=K.u32(ot+17*4)
    d='?'
    if tab and cs[4]:
        e=w(tab+16*(cs[4]//4-1),4)
        d='free' if (e[0]&1 or not e[0]) else tname(w(e[0]&~7,4)[3])+' acc %x body %x'%(e[1],w(w(e[0]&~7,1)[0],1)[0])
        if d=='free' or 1: d+=' raw '+' '.join('%08x'%x for x in e)
    print('pid %d gsec dbg %x lock %d rec %x own %x sem %x  -> %s'%(pid,cs[0],struct.unpack('<i',struct.pack('<I',cs[1]))[0],cs[2],cs[3],cs[4],d))
