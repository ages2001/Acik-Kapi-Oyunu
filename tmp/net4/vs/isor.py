# isor.py URL ls [PREFIX] | get PREFIX DIR : an ISO 9660 (Joliet) image read by HTTP ranges
import sys,struct,subprocess,os
url=sys.argv[1]; cache={}
def rng(o,n):
    r=subprocess.run(['curl','-sS','-f','-m','900','-r','%d-%d'%(o,o+n-1),url],capture_output=True)
    if r.returncode or len(r.stdout)!=n: raise SystemExit('range %d+%d: %s %d'%(o,n,r.stderr.decode(),len(r.stdout)))
    return r.stdout
vd=rng(16*2048,2048*8); root=None; jol=False
for i in range(8):
    d=vd[i*2048:(i+1)*2048]
    if d[0]==1 and not root: root=d[156:190]
    if d[0]==2 and d[88:91] in (b'%/@',b'%/C',b'%/E'): root=d[156:190]; jol=True
    if d[0]==255: break
def ent(b):
    o=0; r=[]
    while o<len(b):
        L=b[o]
        if not L: o=(o//2048+1)*2048; continue
        e=b[o:o+L]; lba,=struct.unpack_from('<I',e,2); sz,=struct.unpack_from('<I',e,10); fl=e[25]; n=e[33:33+e[32]]
        if n not in (b'\0',b'\1'): r.append(((n.decode('utf-16-be') if jol else n.decode('latin1')).split(';')[0],lba,sz,fl&2))
        o+=L
    return r
def walk(lba,sz,p):
    for n,l,s,d in ent(rng(lba*2048,(sz+2047)//2048*2048)):
        if d: yield from walk(l,s,p+n+'/')
        else: yield p+n,l,s
l,=struct.unpack_from('<I',root,2); s,=struct.unpack_from('<I',root,10); pre=sys.argv[3] if len(sys.argv)>3 else ''
files=[f for f in walk(l,s,'') if f[0].lower().startswith(pre.lower())]
if sys.argv[2]=='ls':
    for f in files: print(f[2],f[0])
    print(sum(f[2] for f in files),'bytes')
else:
    for n,l,s in files:
        o=os.path.join(sys.argv[4],n); os.makedirs(os.path.dirname(o),exist_ok=True)
        with open(o,'wb') as fo:
            for k in range(0,s,64<<20): fo.write(rng(l*2048+k,min(64<<20,s-k)))
        print(n,s)
