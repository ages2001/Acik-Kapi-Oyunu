"""expat.py DLL RVA...: the export a place belongs to"""
import sys, struct
b=open(sys.argv[1],'rb').read(); pe=struct.unpack_from('<I',b,60)[0]; ns=struct.unpack_from('<H',b,pe+6)[0]; o=pe+24+struct.unpack_from('<H',b,pe+20)[0]
S=[struct.unpack_from('<8sIIII',b,o+40*i) for i in range(ns)]
def off(r):
    for n,vs,va,rs,rp in S:
        if va<=r<va+max(vs,rs): return r-va+rp
er=struct.unpack_from('<I',b,pe+120)[0]; e=off(er); nf,nn,af,an,ao=struct.unpack_from('<IIIII',b,e+20)
L=[]
for i in range(nn):
    n=off(struct.unpack_from('<I',b,off(an)+4*i)[0]); s=b[n:b.index(b'\0',n)].decode(); k=struct.unpack_from('<H',b,off(ao)+2*i)[0]; L.append((struct.unpack_from('<I',b,off(af)+4*k)[0],s))
L.sort()
for a in sys.argv[2:]:
    a=int(a,16); p=[x for x in L if x[0]<=a][-1]; print('%x = %s+%x'%(a,p[1],a-p[0]))
