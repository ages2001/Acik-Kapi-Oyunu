import struct,sys
d=open(sys.argv[1],'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; n,osz=struct.unpack_from('<H',d,pe+6)[0],struct.unpack_from('<H',d,pe+20)[0]
sec=[struct.unpack_from('<IIII',d,pe+24+osz+40*i+8) for i in range(n)]
off=lambda r: next((r-va+p for vs,va,rs,p in sec if va<=r<va+max(vs,rs)),None)
z=lambda o: d[o:d.index(b'\0',o)].decode('latin-1')
e=off(struct.unpack_from('<I',d,pe+24+96+8)[0]); want=[x.lower() for x in sys.argv[2:]]
while 1:
    ot,_,_,nm,ft=struct.unpack_from('<5I',d,e); e+=20
    if not nm: break
    t=off(ot or ft); l=[]
    while 1:
        v=struct.unpack_from('<I',d,t)[0]; t+=4
        if not v: break
        l.append('#%d'%(v&0xffff) if v&0x80000000 else z(off(v)+2))
    dll=z(off(nm))
    for f in l:
        if not want or any(w in f.lower() for w in want): print(dll,f)
