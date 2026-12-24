# udfr.py URL ls [PREFIX] | get PREFIX DIR : a UDF 1.02 image (Microsoft's DVD images) read by HTTP ranges
import sys,struct,subprocess,os
url=sys.argv[1]; blk={}
def raw(o,n):
    r=subprocess.run(['curl','-sS','-f','-m','900','-r','%d-%d'%(o,o+n-1),url],capture_output=True)
    if r.returncode or len(r.stdout)!=n: raise SystemExit('range %d+%d: %s %d'%(o,n,r.stderr.decode(),len(r.stdout)))
    return r.stdout
C=256*1024
def rng(o,n):                      # small reads through a cache of 256 KB pieces
    if n>C: return raw(o,n)
    out=b''; e=o+n
    while o<e:
        k=o//C
        if k not in blk:
            r=subprocess.run(['curl','-sS','-f','-m','900','-r','%d-%d'%(k*C,k*C+C-1),url],capture_output=True); blk[k]=r.stdout
        t=blk[k][o%C:o%C+min(e-o,C-o%C)]; assert t; out+=t; o+=len(t)
    return out
S=2048; a=rng(256*S,S); assert struct.unpack_from('<H',a)[0]==2
n,l=struct.unpack_from('<II',a,16); part=None
for i in range(n//S):
    d=rng((l+i)*S,S); t,=struct.unpack_from('<H',d)
    if t==5: part,=struct.unpack_from('<I',d,188)
    if t==6: fsd=struct.unpack_from('<IIH',d,248)
    if t==8: break
def fe(lb):
    d=rng((part+lb)*S,S); t,=struct.unpack_from('<H',d); assert t in (261,266),t
    ft=d[16+11]; fl,=struct.unpack_from('<H',d,16+18); sz,=struct.unpack_from('<Q',d,56)
    le,la=struct.unpack_from('<II',d,168) if t==261 else struct.unpack_from('<II',d,208); o=(176 if t==261 else 216)+le; ad=d[o:o+la]; k=fl&7
    if k==3: return ft,sz,ad
    ex=[]; w=8 if k==0 else 16
    for i in range(0,la,w):
        L,p=struct.unpack_from('<II',ad,i); L&=0x3fffffff
        if L: ex.append((p,L))
    return ft,sz,ex
def data(e):
    ft,sz,ex=e
    return ex[:sz] if isinstance(ex,bytes) else b''.join(rng((part+p)*S,L) for p,L in ex)[:sz]
def walk(lb,p):
    b=data(fe(lb)); o=0
    while o+38<=len(b):
        ch=b[o+18]; ln=b[o+19]; ic,=struct.unpack_from('<I',b,o+24); iu,=struct.unpack_from('<H',b,o+36); nm=b[o+38+iu:o+38+iu+ln]; o+=(38+iu+ln+3)&~3
        if ch&8 or ch&4 or not nm: continue
        nm=nm[1:].decode('latin1') if nm[0]==8 else nm[1:].decode('utf-16-be')
        if ch&2: yield from walk(ic,p+nm+'/')
        else: yield p+nm,fe(ic)
f=rng((part+fsd[1])*S,S); root,=struct.unpack_from('<I',f,400+4)
pre=sys.argv[3] if len(sys.argv)>3 else ''
fs=[x for x in walk(root,'') if x[0].lower().startswith(pre.lower()) and not any(k.lower() in x[0].lower() for k in os.environ.get('NOT','\1').split(','))]
if sys.argv[2]=='ls':
    for n,e in fs: print(e[1],n)
else:
    for n,e in fs:
        o=os.path.join(sys.argv[4],n); os.makedirs(os.path.dirname(o),exist_ok=True)
        with open(o,'wb') as fo:
            if isinstance(e[2],bytes): fo.write(e[2][:e[1]])
            else:
                left=e[1]
                for p,L in e[2]:
                    for k in range(0,L,64<<20):
                        q=min(64<<20,L-k,left)
                        if q: fo.write(raw((part+p)*S+k,q)); left-=q
        print(e[1],n)
