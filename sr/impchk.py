import pefile,gzip,sys,re
R='/home/claude/RetroExtender/'
# NT 3.1 exports
nt={}
txt=gzip.open(R+'tools/osexp/nt31.gz','rt').read()
cur=None
for l in txt.splitlines():
    if l.startswith('[') : cur=l.strip('[] ').lower(); nt[cur]=set(); continue
    if cur is None:
        m=re.match(r'(\S+\.\w+):?\s*(.*)',l)
        if m: nt[m[1].lower()]=set(m[2].split()); continue
    else: nt[cur].update(l.split())
print('nt dlls',len(nt), list(nt)[:5])
pefile.MAX_SYMBOL_COUNT=0x10000
p=pefile.PE(R+'bin/x86/REXSHIM.dll'); sh={e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
p=pefile.PE(R+'bin/x86/REXCORE.dll'); sh|={e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
bulk=set(re.findall(r'^(\S+)\s+rexb_',open(R+'src/shim/exports.txt').read(),re.M))
for f in sys.argv[1:]:
    p=pefile.PE(f)
    for attr in ('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
        for e in getattr(p,attr,[]):
            d=e.dll.decode().lower(); have=nt.get(d,set()) | nt.get(d.rsplit('.',1)[0],set())
            miss=[]; st=[]
            for i in e.imports:
                n=i.name.decode() if i.name else '#%d'%i.ordinal
                if n in have: continue
                if n in sh: (st.append(n) if n in bulk else None); continue
                miss.append(n)
            if miss or st: print(f.split('/')[-1],d,'MISSING',miss,'| STUB',st)
