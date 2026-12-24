import sys,struct
for fn in sys.argv[1:]:
    d=open(fn,'rb').read(); e=struct.unpack_from('<I',d,0x3c)[0]
    m,ns,ts,ps,nsy,so,ch=struct.unpack_from('<HHIIIHH',d,e+4)
    o=e+24
    f=struct.unpack_from('<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII',d,o)
    names='magic lmaj lmin code idata udata entry bcode bdata base salign falign osmaj osmin imaj imin smaj smin win32 sizeimg sizehdr chk subsys dllch sr sc hr hc lf nd'.split()
    print(fn,len(d),'machine %x sections %d ts %x opt %x char %x e_lfanew %x'%(m,ns,ts,so,ch,e))
    print(' '.join('%s=%x'%(a,b) for a,b in zip(names,f)))
    nd=f[-1]
    for i in range(min(nd,16)):
        a,b=struct.unpack_from('<II',d,o+96+8*i)
        if a or b: print('  dir',i,'%x %x'%(a,b))
    s=o+so
    for i in range(ns):
        n,vs,va,rs,rp,x,y,z,w,c=struct.unpack_from('<8sIIIIIIHHI',d,s+40*i)
        print('  ',n.rstrip(b'\0').decode('latin1'),'vs %x va %x rs %x rp %x ch %x'%(vs,va,rs,rp,c))
