# need.py OS FILE... : per DLL that has a runtime copy: the functions a file imports from it that neither OS nor REXSHIM (not as a stub) has
import sys,os,re,pefile,gzip
sys.path.insert(0,'/home/claude/wt/os/tools'); import tiercheck as t, mkpkg
R='/home/claude/wt/os/'
db=t.load_db(); w=db[sys.argv[1]]
api=set(re.findall(r'"([A-Za-z0-9_]+)"', open(R+'include/rexapis.h').read().split('REX_SHIM_APIS[]')[1].split('};')[0]))
bulk=set(re.findall(r'"([A-Za-z0-9_]+)"', open(R+'include/rexbulk.h').read().split('REX_BULK_APIS[]')[1].split('};')[0]))
uapi=set(re.findall(r'"([A-Za-z0-9_]+)"', open(R+'include/rexuniapis.h').read()))
ros=dict(mkpkg.ROSRT_SET)
for f in sys.argv[2:]:
    try: p=pefile.PE(f,fast_load=True); p.parse_data_directories(directories=[1,13])
    except Exception as e: print(f,e); continue
    if p.FILE_HEADER.Machine!=0x14c: continue
    o=[]
    for a in ('DIRECTORY_ENTRY_IMPORT','DIRECTORY_ENTRY_DELAY_IMPORT'):
        for e in getattr(p,a,[]):
            d=e.dll.decode().lower()
            if d not in ros: continue
            have=w.get(d,set()); n=[(i.name.decode() if i.name else '#%d'%i.ordinal) for i in e.imports]
            m=[x for x in n if x not in have and x not in api]
            st=[x for x in m if x in bulk]
            o.append('%s%s%s: %d imported, %s'%('delay ' if 'DELAY' in a else '',d,'' if d in w else ' (none)',len(n), 'all there' if not m else 'missing %s stub %s'%([x for x in m if x not in st],st)))
    if o: print('==',os.path.basename(f)); print('   '+'\n   '.join(o))
