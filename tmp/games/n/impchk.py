# impchk.py DIR FILE... : imports of FILE that the DLLs in DIR do not export (own export reader: pefile stops at 8192 names)
import pefile,os,sys,struct
M={'libfre~1.dll':'libfreetype-6.dll','libgcc~1.dll':'libgcc_s_dw2-1.dll','libstd~1.dll':'libstdc++-6.dll'}
D=sys.argv[1]+'/'; fs={x.lower():x for x in os.listdir(D)}; C={}
def names(p):
    b=open(p,'rb').read(); pe=struct.unpack_from('<I',b,60)[0]; n=struct.unpack_from('<H',b,pe+6)[0]; o=pe+24+struct.unpack_from('<H',b,pe+20)[0]
    S=[struct.unpack_from('<8sIIII',b,o+40*i) for i in range(n)]
    def f(r):
        for nm,vs,va,rs,rp in S:
            if va<=r<va+max(vs,rs): return rp+r-va
    e=struct.unpack_from('<IIHHIIIIIII',b,f(struct.unpack_from('<I',b,pe+24+96)[0])); r=set()
    for i in range(e[7]): q=f(struct.unpack_from('<I',b,f(e[9])+4*i)[0]); r.add(b[q:b.index(b'\0',q)].decode('latin1'))
    return r
for f in sys.argv[2:]:
    for d in pefile.PE(f).DIRECTORY_ENTRY_IMPORT:
        n=d.dll.decode().lower(); n=M.get(n,n); hit=0
        for k in (n,'b70_'+n):
            if k in fs and os.path.getsize(D+fs[k]):
                hit=1
                if k not in C: C[k]=names(D+fs[k])
                m=[i.name.decode() if i.name else '#%d'%i.ordinal for i in d.imports if not i.name or i.name.decode() not in C[k]]
                if m: print(os.path.basename(f),k,'misses',m[:12])
        if not hit: print(os.path.basename(f),n,'(no file)')
