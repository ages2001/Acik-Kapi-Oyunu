#!/usr/bin/env python3
"""pinv.py FILES... : (static) the functions .NET assemblies call through P/Invoke that neither NT 3.1 nor REXSHIM / REXCORE / a runtime DLL of RetroExtender has"""
import sys,dnfile,gzip,re,glob,os,pefile
R='/home/claude/RetroExtender/'; nt={}; cur=None
for l in gzip.open(R+'tools/osexp/nt31.gz','rt').read().splitlines():
    if l.startswith('['): cur=l.strip('[] ').lower(); nt[cur]=set(); continue
    if cur is None:
        m=re.match(r'(\S+\.\w+):?\s*(.*)',l)
        if m: nt[m[1].lower()]=set(m[2].split()); continue
    else: nt[cur].update(l.split())
def ex(p):
    q=pefile.PE(p,fast_load=True); q.parse_data_directories([0]); d=getattr(q,'DIRECTORY_ENTRY_EXPORT',None)
    return {e.name.decode() for e in d.symbols if e.name} if d else set()
sh=ex(R+'bin/x86/REXSHIM.dll')|ex(R+'bin/x86/REXCORE.dll'); own={}
for f in glob.glob(R+'runtime/rosrt/*.dll')+glob.glob(R+'bin/x86/*.dll'): own.setdefault(os.path.basename(f).lower(),set()).update(ex(f))
bulk=set(re.findall(r'^(\S+)\s+rexb_',open(R+'src/shim/exports.txt').read(),re.M))
miss={}; stub={}; tot=0
for f in sys.argv[1:]:
    try: pe=dnfile.dnPE(f)
    except Exception: continue
    if not pe.net or not getattr(pe.net.mdtables,'ImplMap',None): continue
    for r in pe.net.mdtables.ImplMap.rows:
        d=str(r.ImportScope.row.Name).lower(); n=str(r.ImportName); tot+=1
        if not re.search(r'\.(dll|drv|ocx|cpl)$',d): d+='.dll'
        h=nt.get(d,set())|nt.get(d[:-4],set()); c=[n,n+'A',n+'W']
        if any(x in h for x in c): continue
        if any(x in own.get(d,()) for x in c): continue
        if any(x in sh and x not in bulk for x in c): continue
        (stub if any(x in bulk for x in c) else miss).setdefault((d,n),set()).add(os.path.basename(f))
print(tot,'P/Invoke entries;',len(miss),'missing,',len(stub),'only stand-ins')
for t,m in (('MISSING',miss),('STAND-IN',stub)):
    by={}
    for (d,n),fs in m.items(): by.setdefault(d,[]).append(n+'('+','.join(sorted(x[:14] for x in fs))[:40]+')')
    for d in sorted(by): print(t,d,len(by[d]),' '.join(sorted(by[d]))[:1500])
