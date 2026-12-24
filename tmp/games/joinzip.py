# read a split zip without joining it on disk: list / extract
import io, os, sys, zipfile
U='/mnt/user-data/uploads/'
class Join(io.RawIOBase):
    def __init__(s, parts):
        s.p=[(open(x,'rb'),os.path.getsize(x)) for x in parts]; s.n=sum(z for _,z in s.p); s.o=0
    def seekable(s): return True
    def readable(s): return True
    def tell(s): return s.o
    def seek(s,o,w=0):
        s.o = o if w==0 else s.o+o if w==1 else s.n+o
        return s.o
    def read(s,n=-1):
        if n is None or n<0: n=s.n-s.o
        out=[]; o=s.o
        for f,z in s.p:
            if n<=0: break
            if o>=z: o-=z; continue
            while n>0 and o<z:
                f.seek(o); b=f.read(min(n,z-o)); 
                if not b: break
                out.append(b); n-=len(b); s.o+=len(b); o+=len(b)
            o=0
        return b''.join(out)
    def readinto(s,b):
        d=s.read(len(b)); b[:len(d)]=d; return len(d)
sets={'AOXXL':['AO_XXL_Original_399M_zip.001','AO_XXL_Original_399M_zip.002'],
 'FLT':['FLT-AO-XXL-399M_zip_1.001','FLT-AO-XXL-399M_zip_1.002'],
 'GTAVC':['GTA_Vice_City_299M_zip_2.00%d'%i for i in range(1,6)],
 'GTASA':['GTA-SA-EK-399M_zip_2.001','GTA-SA-EK-399M_zip_2.002','GTA-SA-EK-399M_zip.003']}
def opn(n): return zipfile.ZipFile(Join([U+x for x in sets[n]]))
