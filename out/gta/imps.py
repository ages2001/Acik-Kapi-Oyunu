#!/usr/bin/env python3
"""imps.py : (static, nothing is written or run) the functions that the EXE and DLL files inside a split ZIP import"""
import io,sys,zipfile,struct,os
class Parts(io.RawIOBase):
    def __init__(s,ps): s.f=[open(p,'rb') for p in ps]; s.z=[os.path.getsize(p) for p in ps]; s.n=sum(s.z); s.p=0
    def readable(s): return True
    def seekable(s): return True
    def tell(s): return s.p
    def seek(s,o,w=0): s.p=o if w==0 else s.p+o if w==1 else s.n+o; return s.p
    def readinto(s,b):
        n=len(b); g=0; o=0
        for f,z in zip(s.f,s.z):
            if s.p<o+z and g<n:
                f.seek(s.p-o); d=f.read(min(n-g,z-(s.p-o))); b[g:g+len(d)]=d; g+=len(d); s.p+=len(d)
            o+=z
        return g
def imports(b):
    if b[:2]!=b'MZ' or len(b)<64: return None
    o=struct.unpack_from('<I',b,60)[0]
    if b[o:o+4]!=b'PE\0\0': return None
    n=struct.unpack_from('<H',b,o+6)[0]; opt=o+24
    if struct.unpack_from('<H',b,opt)[0]!=0x10b: return None
    S=[(b[opt+struct.unpack_from('<H',b,o+20)[0]+i*40:][:8].rstrip(b'\0').decode('latin-1'),)+struct.unpack_from('<IIII',b,opt+struct.unpack_from('<H',b,o+20)[0]+i*40+8) for i in range(n)]
    def off(r):
        for _,vs,va,rs,ro in S:
            if va<=r<va+max(vs,rs) and r-va<rs: return r-va+ro
        return r if r<0x1000 else None
    def z(r):
        q=off(r); return b[q:b.index(b'\0',q)].decode('latin-1') if q is not None else '?'
    res={}; r=struct.unpack_from('<I',b,opt+96+8)[0]; q=off(r) if r else None
    while q is not None:
        d=struct.unpack_from('<5I',b,q)
        if not d[3]: break
        dll=z(d[3]).lower(); t=off(d[0]) if d[0] and off(d[0]) is not None and struct.unpack_from('<I',b,off(d[0]))[0] else off(d[4]); L=[]
        while t is not None:
            v=struct.unpack_from('<I',b,t)[0]
            if not v: break
            L.append('#%d'%(v&0xffff) if v&0x80000000 else z(v+2)); t+=4
        res.setdefault(dll,[]).extend(L); q+=20
    return [x[0] for x in S],struct.unpack_from('<I',b,o+8)[0],res
z=zipfile.ZipFile(io.BufferedReader(Parts(sys.argv[2:]),1<<20))
if sys.argv[1]=='-l':
    for i in z.infolist():
        if i.filename.lower().endswith(('.exe','.dll','.asi','.ax','.cab','.iso','.bin','.zip','.msi','.sys','.ocx','.flt')) or i.file_size>50<<20: print(i.file_size,i.filename)
else:
    import json; out={}
    for i in z.infolist():
        if i.filename.lower().endswith(('.exe','.dll','.ax','.asi','.ocx','.flt')) and i.file_size<60<<20:
            b=z.read(i); r=imports(b)
            if r: out[i.filename]={'sections':r[0],'time':r[1],'imports':r[2]}
    json.dump(out,open(sys.argv[1],'w'),indent=1); print({k:sum(len(x) for x in v['imports'].values()) for k,v in out.items()})
