# all import descriptors of a PE32 file (pefile stops early with hundreds of them): DLL -> names
import sys,struct,collections
def imports(fn):
    d=open(fn,'rb').read(); pe,=struct.unpack_from('<I',d,0x3c); n,=struct.unpack_from('<H',d,pe+6); so,=struct.unpack_from('<H',d,pe+20); opt=pe+24
    sec=[struct.unpack_from('<8sIIII',d,opt+so+40*i) for i in range(n)]
    def off(r):
        for nm,vs,va,rs,ro in sec:
            if va<=r<va+max(vs,rs): return r-va+ro
        return None
    rva,sz=struct.unpack_from('<II',d,opt+96+8)
    o=off(rva); c=collections.OrderedDict()
    def z(r):
        p=off(r); return d[p:d.index(b'\0',p)].decode('latin1')
    while 1:
        ilt,t,f,nm,iat=struct.unpack_from('<IIIII',d,o); o+=20
        if not nm: break
        l=c.setdefault(z(nm),[]); q=off(ilt or iat); k=0
        while 1:
            v,=struct.unpack_from('<I',d,q+4*k)
            if not v: break
            l.append(('#%d'%(v&0xffff) if v>>31 else z(v+2), iat+4*k)); k+=1
    return c
if __name__=='__main__':
    for f in sys.argv[1:]:
        c=imports(f)
        for k,v in c.items(): print(k,len(v),' '.join(sorted(a for a,b in v)))
