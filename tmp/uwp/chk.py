# chk.py DIR: imports of the DLLs there that neither they nor NT 3.1 have
import pefile,sys,os,gzip
d=sys.argv[1]; nt={}
for l in gzip.open('/home/claude/wt/uwp/tools/osexp/nt31.gz','rt'):
    w=l.split()
    if w: nt[w[0].upper()]=set(w[1:])
F={}
for f in os.listdir(d):
    p=pefile.PE(os.path.join(d,f),fast_load=True); p.parse_data_directories([0,1]); F[f.upper()]=p
ex={n:({e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name} if hasattr(p,'DIRECTORY_ENTRY_EXPORT') else set()) for n,p in F.items()}
for n,p in F.items():
    for i in getattr(p,'DIRECTORY_ENTRY_IMPORT',[]):
        q=i.dll.decode().upper(); h=ex.get(q) or nt.get(q)
        if h is None: print(n,'needs DLL',q,[x.name for x in i.imports][:4]); continue
        m=[x.name.decode() for x in i.imports if x.name and x.name.decode() not in h]
        if m: print(n,'<-',q,m)
