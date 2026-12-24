import sys,zipfile,struct,io
src=open('/home/claude/out/gta/imps.py').read().split("z=zipfile.ZipFile(")[0]; g={}; exec(compile(src,'imps','exec'),g)
U='/mnt/user-data/uploads/'; z=zipfile.ZipFile(io.BufferedReader(g['Parts']([U+'AO_XXL_Original_399M_zip.001',U+'AO_XXL_Original_399M_zip.002']),1<<20)); i=[x for x in z.infolist() if x.filename.lower().endswith('.iso')][0]
f=z.open(i); head=f.read(4<<20)
def rec(b): return struct.unpack_from('<I',b,2)[0],struct.unpack_from('<I',b,10)[0],b[25],b[33:33+b[32]]
pv=head[16*2048:17*2048]; root=rec(pv[156:190]); at={}
def walk(path,lba,n):
    d=head[lba*2048:lba*2048+n]; o=0
    while o<n:
        l=d[o]
        if not l: o=(o//2048+1)*2048; continue
        a,sz,fl,nm=rec(d[o:o+l]); o+=l
        if nm in (b'\0',b'\1'): continue
        nm=nm.decode('latin-1').split(';')[0]
        if fl&2: walk(path+nm+'/',a,sz)
        else: at[path+nm]=(a,sz)
walk('/',root[0],root[1]); a,sz=at['/DATAS/DATA1.CAB']
if a*2048>len(head): f.read(a*2048-len(head)); first=b''
else: first=head[a*2048:]
o=open(sys.argv[1],'wb'); left=sz
if first: o.write(first[:left]); left-=len(first)
while left>0:
    b=f.read(min(left,8<<20)); o.write(b); left-=len(b)
o.close(); print(sz)
