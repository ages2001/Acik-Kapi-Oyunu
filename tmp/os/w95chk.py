# imports of programs that end at a stub of Windows 95 (or at nothing) although REX prepared them
import sys,os,re,collections,pefile,pickle
from capstone import *
R='/home/claude/wt/os/'
md=Cs(CS_ARCH_X86,CS_MODE_32)
def names(p,a):
    t=open(R+p).read().split(a)[1].split('};')[0]; return set(re.findall(r'"([A-Za-z0-9_@?$]+)"',t))
uni=names('include/rexuniapis.h','REX_UNI_APIS[]'); shim=names('include/rexapis.h','REX_SHIM_APIS[]'); core=names('include/rexcorel.h','REX_CORE_APIS[]')
bulk=names('include/rexbulk.h','[] =') if os.path.exists(R+'include/rexbulk.h') else set()
def stubkind(p,a):
    d=p.get_data(a,24); i=list(md.disasm(d,0))[:4]
    if not i: return None
    t=[(x.mnemonic,x.op_str) for x in i]
    if t[0]==('xor','eax, eax') and len(t)>2 and t[1][0]=='mov' and t[1][1].startswith('cl,') and t[2][0]=='jmp': return 'stub0'
    if t[0][0] in('or','mov') and len(t)>2 and t[1][0]=='mov' and t[1][1].startswith('cl,') and t[2][0]=='jmp': return 'stub'
    if t[0][0]=='mov' and t[0][1].startswith('cl,') and t[1][0]=='jmp': return 'stub'
    if t[0][0]=='push' and t[1][0]=='call' and t[2][0]=='xor' and t[3][0]=='ret': return 'stubc'
    if t[0]==('xor','eax, eax') and t[1][0]=='ret': return 'zero'
    if t[0][0]=='mov' and t[0][1].startswith('eax, ') and t[1][0]=='ret': return 'const '+t[0][1][5:]
    if t[0][0]=='push' and t[1][0]=='call' and t[2][0] in('mov','or') and t[3][0]=='ret': return 'stubc'
    return None
S={}
for f in os.listdir('/tmp/os/sys95'):
    p=pefile.PE('/tmp/os/sys95/'+f,fast_load=True); p.parse_data_directories([0])
    d={}
    for e in p.DIRECTORY_ENTRY_EXPORT.symbols:
        if e.name:
            try: d[e.name.decode()]=stubkind(p,e.address) if not e.forwarder else None
            except Exception: d[e.name.decode()]=None
    S[f.lower()]=d
pickle.dump(S,open('/tmp/os/s95.pkl','wb'))
if __name__=='__main__':
    hit=collections.defaultdict(set)
    for root in sys.argv[1:]:
        L=[root] if os.path.isfile(root) else [os.path.join(a,f) for a,_,c in os.walk(root) for f in c if f.lower().endswith(('.exe','.dll','.ocx','.cpl'))]
        for f in L:
            try:
                p=pefile.PE(f,fast_load=True)
                if p.FILE_HEADER.Machine!=0x14c: continue
                p.parse_data_directories([1,13])
            except Exception: continue
            for d in list(getattr(p,'DIRECTORY_ENTRY_IMPORT',[]))+list(getattr(p,'DIRECTORY_ENTRY_DELAY_IMPORT',[])):
                n=d.dll.decode('latin1').lower(); t=S.get(n if '.' in n else n+'.dll')
                if t is None: continue
                for i in d.imports:
                    if not i.name: continue
                    s=i.name.decode('latin1')
                    if s in uni or s in core or s in shim: continue
                    if s not in t: hit[(n,s,'MISSING')].add(os.path.basename(f))
                    elif t[s]: hit[(n,s,t[s])].add(os.path.basename(f))
            p.close()
    for (n,s,k),v in sorted(hit.items()): print('%-13s %-34s %-10s %3d %s'%(n,s,k,len(v),' '.join(sorted(v)[:5])))
