import sys; sys.path.insert(0,'/tmp/net4')
from dig import *
import hashlib
for f in sys.argv[1:]:
    c=CFB(open(f,'rb').read()); sig=ex=None
    for k in c.kids(0):
        if c.name(k)==SIGX: ex=c.data(k)
    out=[]
    def meta(i):
        e=c.e[i]; t=e[66]; r=b''
        if t!=5: r+=c.name(i)
        r+= e[80:96] if t!=2 else e[120:124]
        r+= e[96:100]
        if t!=5: r+=e[100:116]
        return r
    def walk(i):
        out.append(meta(i))
        for k in sorted(c.kids(i),key=functools.cmp_to_key(lambda a,b:cmpn(c.name(a)+b'\0\0',c.name(b)+b'\0\0'))):
            if i==0 and c.name(k) in(SIG,SIGX): continue
            if c.e[k][66]==2: out.append(meta(k))
            elif c.e[k][66]==1: walk(k)
    walk(0)
    print(f, ex and ex.hex(), hashlib.sha256(b''.join(out)).hexdigest())
