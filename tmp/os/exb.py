import sys,struct
d=open(sys.argv[1],'rb').read(); pe=struct.unpack('<I',d[0x3c:0x40])[0]; L=int(sys.argv[2]); want=set(sys.argv[3:])
n,=struct.unpack('<H',d[pe+6:pe+8]); o,=struct.unpack('<H',d[pe+20:pe+22])
sec=[struct.unpack('<8sIIII',d[pe+24+o+40*i:pe+24+o+40*i+24]) for i in range(n)]
off=lambda r: next((ro+r-va for nm,vs,va,rs,ro in sec if va<=r<va+max(vs,rs)),None)
e=off(struct.unpack('<I',d[pe+120:pe+124])[0]); b,nf,nn,af,an,ao=struct.unpack('<IIIIII',d[e+16:e+40])
for i in range(nn):
    s=off(struct.unpack('<I',d[off(an)+4*i:off(an)+4*i+4])[0]); nm=d[s:d.index(b'\0',s)].decode()
    if not want or nm in want:
        k,=struct.unpack('<H',d[off(ao)+2*i:off(ao)+2*i+2]); r,=struct.unpack('<I',d[off(af)+4*k:off(af)+4*k+4]); q=off(r); print(nm,hex(r),d[q:q+L].hex() if q else '')
