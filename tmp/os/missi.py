# missi.py FILE... : imports neither NT 3.1's own DLLs, nor REXSHIM, nor the runtime DLLs of REX have; forwarders of the runtime DLLs
import pefile,glob,re,os,sys
R='/home/claude/wt/os/'
ex=set(l.split()[0].split('=')[0] for l in open(R+'src/shim/exports.txt') if l.strip() and not l.startswith(('#',';')))
if os.environ.get('UNI'): ex|=set(l.split()[0].split('=')[0] for l in open(R+'src/uni/exports.txt') if l.strip() and not l.startswith(('#',';')))
om={}
for a,b,c in re.findall(r'\{ "([^"]+)",\s*(\d+), "([^"]+)" \}',open(R+'include/rexordmap.h').read()): om[(a.lower(),int(b))]=c
rt={os.path.basename(f).lower():f for f in glob.glob(R+'runtime/rosrt/*.dll')}
cache={}
def exps(p):
    if p not in cache:
        try: cache[p]={ (s.name.decode() if s.name else None,s.ordinal):(s.forwarder.decode() if s.forwarder else None) for s in pefile.PE(p).DIRECTORY_ENTRY_EXPORT.symbols}
        except Exception: cache[p]=None
    return cache[p]
def sysd(n):
    p=os.environ.get('SD','/tmp/os/s31')+'/'+n.lower(); return exps(p) if os.path.exists(p) else None
for f in sys.argv[1:]:
    pe=pefile.PE(f,fast_load=True); pe.parse_data_directories([1,13]); d0={x.lower() for x in os.listdir(os.path.dirname(f))}
    st=[d.dll for d in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[])]
    for d in list(getattr(pe,'DIRECTORY_ENTRY_IMPORT',[]))+list(getattr(pe,'DIRECTORY_ENTRY_DELAY_IMPORT',[])):
        n=d.dll.decode().lower()
        if n in d0: continue
        s=sysd(n); r=exps(rt[n]) if n in rt else None; bad=[]
        for i in d.imports:
            nm=i.name.decode() if i.name else om.get((n,i.ordinal))
            if nm and (nm in ex): continue
            if i.name and s and any(k[0]==nm for k in s): continue
            if r:
                h=[v for k,v in r.items() if (nm and k[0]==nm) or (not i.name and k[1]==i.ordinal)]
                if h: 
                    if h[0]: bad.append((nm or '#%d'%i.ordinal)+'->'+h[0])
                    continue
            bad.append(nm or '#%d'%i.ordinal)
        if bad: print(os.path.basename(f),n,'' if s or r else '(no DLL)','' if d.dll in st else 'delay',' '.join(bad[:30]))
