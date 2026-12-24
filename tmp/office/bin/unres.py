#!/usr/bin/env python3
"""unres.py GUESTDIR FILE : the imports of a prepared file in the guest that no DLL there has (its folder, then the system's)"""
import sys, subprocess, os, tempfile, pefile
V=['python3','/tmp/office/bin/vm.py']; env=dict(os.environ)
C='/tmp/office/nt/cache'; os.makedirs(C,exist_ok=True)
def get(p,fresh=False):
    f=C+'/'+p.replace('/','_').replace(':','').upper()
    if fresh or not os.path.exists(f):
        r=subprocess.run(V+['get',p],capture_output=True)
        if r.returncode or not r.stdout: return None
        open(f,'wb').write(r.stdout)
    return f
def exps(f):
    pe=pefile.PE(f,fast_load=True); pe.parse_data_directories(directories=[0]); n=set(); o=set()
    for s in getattr(pe,'DIRECTORY_ENTRY_EXPORT',type('x',(),{'symbols':[]})).symbols:
        o.add(s.ordinal); n.add(s.name.decode() if s.name else None)
    return n,o
d,fn=sys.argv[1].rstrip('/'),sys.argv[2]
f=get(d+'/'+fn,True); pe=pefile.PE(f,fast_load=True); pe.parse_data_directories(directories=[1]); img=pe.get_memory_mapped_image(); base=pe.OPTIONAL_HEADER.ImageBase
def thunks(e):
    import struct
    r=e.struct.FirstThunk; k=0
    while True:
        v=struct.unpack_from('<I',img,r+4*k)[0]
        if not v: return
        yield (None,v&0xffff) if v&0x80000000 else (img[v+2:img.index(b'\0',v+2)].decode('latin1'),0)
        k+=1
for e in pe.DIRECTORY_ENTRY_IMPORT:
    dll=e.dll.decode(); g=get(d+'/'+dll,True) or get('C:/WINNT31/SYSTEM32/'+dll)
    if not g: print(dll,'NOT FOUND'); continue
    n,o=exps(g); m=[a or '#%d'%b for a,b in thunks(e) if (a and a not in n) or (not a and b not in o)]
    print('%-14s %3d imports%s'%(dll,len(e.imports),'  MISSING: '+' '.join(sorted(set(m))) if m else ''))
