#!/usr/bin/env python3
"""xxl.py OUT.json PARTS... : the same for the EXE and DLL files on the ISO 9660 image inside the split ZIP (read as a stream, nothing is written)"""
import sys,zipfile,struct,json,io,importlib.util
s=importlib.util.spec_from_file_location('imps','/home/claude/out/gta/imps.py'); src=open('/home/claude/out/gta/imps.py').read().split("z=zipfile.ZipFile(")[0]; g={}; exec(compile(src,'imps','exec'),g)
z=zipfile.ZipFile(io.BufferedReader(g['Parts'](sys.argv[2:]),1<<20)); i=[x for x in z.infolist() if x.filename.lower().endswith('.iso')][0]
iso=z.read(i) if i.file_size<800<<20 else None
def rec(b):
    return struct.unpack_from('<I',b,2)[0],struct.unpack_from('<I',b,10)[0],b[25],b[33:33+b[32]]
pv=iso[16*2048:17*2048]; root=rec(pv[156:190]); out={}; names=[]
def walk(path,lba,n):
    d=iso[lba*2048:lba*2048+n]; o=0
    while o<n:
        l=d[o]
        if not l: o=(o//2048+1)*2048; continue
        a,sz,fl,nm=rec(d[o:o+l]); o+=l
        if nm in (b'\0',b'\1'): continue
        nm=nm.decode('latin-1').split(';')[0]
        if fl&2: walk(path+nm+'/',a,sz)
        else:
            names.append((path+nm,sz))
            if nm.lower().endswith(('.exe','.dll')):
                r=g['imports'](iso[a*2048:a*2048+sz])
                if r: out[path+nm]={'sections':r[0],'time':r[1],'imports':r[2]}
walk('/',root[0],root[1]); json.dump(out,open(sys.argv[1],'w'),indent=1)
print({k:sum(len(x) for x in v['imports'].values()) for k,v in out.items()}); print(len(names),[x for x in names if x[1]>30<<20 or x[0].lower().endswith(('.exe','.cab','.msi'))][:30])
