# chk2.py DIR: imports that neither the package nor REXSHIM (exports.txt) / NT 3.1 have
import pefile,sys,os,gzip,re
d=sys.argv[1]; R='/home/claude/wt/uwp/'
nt=set()
for l in gzip.open(R+'tools/osexp/nt31.gz','rt'): nt|=set(l.split()[1:])
sh={l.split()[0] for l in open(R+'src/shim/exports.txt') if l.strip() and l[0]!='#'}
stub={l.split()[0] for l in open(R+'src/shim/exports.txt') if 'rexb_' in l}
F={f.upper():pefile.PE(os.path.join(d,f),fast_load=True) for f in os.listdir(d) if f.lower().endswith(('.dll','.exe'))}
for p in F.values(): p.parse_data_directories([0,1,13])
ex={n:({e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name} if hasattr(p,'DIRECTORY_ENTRY_EXPORT') else set()) for n,p in F.items()}
for n,p in sorted(F.items()):
    for a in('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
        for i in getattr(p,a,[]):
            q=i.dll.decode().upper()
            if q in ex: m=[x.name.decode() for x in i.imports if x.name and x.name.decode() not in ex[q]]; st=[]
            else:
                names=[x.name.decode() if x.name else '#%d'%x.ordinal for x in i.imports]; m=[x for x in names if x not in sh and x not in nt]; st=[x for x in names if x in stub and x not in nt]
            if q.startswith('API-MS-WIN-CRT'): m=[]
            if m or st: print(n,'<-',q,'MISSING' if m else '',m,'STUB' if st else '',st)
