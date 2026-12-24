# imp2.py DLL SEARCHDIR... : imports whose function the DLL found in SEARCHDIR has not (tables read by hand)
import struct,sys,os
class P:
    def __init__(s,f):
        s.d=d=open(f,'rb').read(); pe=struct.unpack_from('<I',d,60)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; o=pe+24; os_=struct.unpack_from('<H',d,pe+20)[0]
        s.dd=[struct.unpack_from('<II',d,o+96+8*i) for i in range(16)]; s.sec=[struct.unpack_from('<IIII',d,o+os_+40*i+8) for i in range(n)]
    def off(s,r):
        for vs,va,rs,p in s.sec:
            if va<=r<va+max(vs,rs): return r-va+p
        return None
    def st(s,r):
        o=s.off(r); return s.d[o:s.d.index(b'\0',o)].decode('latin1')
    def exports(s):
        e=s.off(s.dd[0][0]); nf,nn,af,an,ao=struct.unpack_from('<IIIII',s.d,e+20); t=s.off(an); base=struct.unpack_from('<I',s.d,e+16)[0]
        return {s.st(struct.unpack_from('<I',s.d,t+4*i)[0]) for i in range(nn)},(base,nf)
    def imports(s):
        i=s.off(s.dd[1][0])
        while 1:
            il,_,_,nm,ft=struct.unpack_from('<IIIII',s.d,i)
            if not nm: return
            t=s.off(il or ft); r=[]
            while 1:
                v=struct.unpack_from('<I',s.d,t)[0]
                if not v: break
                r.append('#%d'%(v&0xffff) if v>>31 else s.st(v+2)); t+=4
            yield s.st(nm),r; i+=20
p=P(sys.argv[1])
for n,r in p.imports():
    f=None
    for d in sys.argv[2:]:
        for x in os.listdir(d):
            if x.lower()==n.lower(): f=os.path.join(d,x); break
        if f: break
    if not f: print(n,'- no such file'); continue
    e,_=P(f).exports(); print(n,len(r),'missing:',[x for x in r if x[0]!='#' and x not in e])
