#!/usr/bin/env python3
"""chk.py : (static) what the games' files import, against each system's own exports and RetroExtender's"""
import json,gzip,re,glob,os,pefile
R='/home/claude/RetroExtender/'
def sysexp(f):
    nt={}; cur=None
    for l in gzip.open(f,'rt').read().splitlines():
        if l.startswith('['): cur=l.strip('[] ').lower(); nt[cur]=set(); continue
        if cur is None:
            m=re.match(r'(\S+\.\w+):?\s*(.*)',l)
            if m: nt[m[1].lower()]=set(m[2].split()); continue
        else: nt[cur].update(l.split())
    return nt
S={os.path.basename(f)[:-3]:sysexp(f) for f in sorted(glob.glob(R+'tools/osexp/*.gz'))}
def ex(p):
    q=pefile.PE(p,fast_load=True); q.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT']])
    d=getattr(q,'DIRECTORY_ENTRY_EXPORT',None)
    return ({e.name.decode() for e in d.symbols if e.name}|{'#%d'%e.ordinal for e in d.symbols}) if d else set()
sh=ex(R+'bin/x86/REXSHIM.dll')|ex(R+'bin/x86/REXCORE.dll'); dx=ex(R+'bin/x86/REXDX.dll'); own={os.path.basename(f).lower():ex(f) for f in glob.glob(R+'bin/x86/*.dll')}
for f in glob.glob(R+'bin/x86/ROSRT/*.dll')+glob.glob(R+'runtime/rosrt/*.dll'): own.setdefault(os.path.basename(f).lower(),ex(f))
bulk=set(re.findall(r'^(\S+)\s+rexb_',open(R+'src/shim/exports.txt').read(),re.M))
games={'GTA SA':('sa',None),'GTA VC':('vc',None),'Asterix XXL':('xxl',None)}
if __name__=='__main__':
    print('systems',list(S))
    for g,(n,_) in games.items():
        d=json.load(open('/home/claude/out/gta/%s.json'%n)); names={k.split('/')[-1].lower() for k in d}
        want={}
        for k,v in d.items():
            for dll,fs in v['imports'].items():
                if dll in names or dll=='mss32.dll': continue
                want.setdefault(dll,set()).update(fs)
        tot=sum(len(x) for x in want.values()); print('==',g,'files',len(d),'system functions',tot,'in',len(want),'DLLs')
        for s in S:
            have=S[s]; a=b=c=0; miss=[]; st=[]
            for dll,fs in want.items():
                h=have.get(dll,set())|have.get(dll.rsplit('.',1)[0],set())
                for f in fs:
                    if f in h: a+=1
                    elif f in bulk and f in sh: st.append(dll+'!'+f)
                    elif f in sh or f in own.get(dll,()) or (dll in ('ddraw.dll','d3d8.dll','d3d9.dll','dinput8.dll','dinput.dll','dsound.dll') and f in dx): b+=1
                    else: miss.append(dll+'!'+f)
            print('  %-8s own %4d  REX %4d  only a stand-in %d %s  missing %d %s'%(s,a,b,len(st),st[:8],len(miss),miss[:12]))
