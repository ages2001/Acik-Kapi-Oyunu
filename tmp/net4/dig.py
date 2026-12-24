import struct,hashlib,sys
def u16(d,o): return struct.unpack_from('<H',d,o)[0]
def u32(d,o): return struct.unpack_from('<I',d,o)[0]
def der(b,p=0):
    t,n=b[p],b[p+1]; p+=2
    if n&0x80: k=n&0x7f; n=int.from_bytes(b[p:p+k],'big'); p+=k
    return t,p,p+n
def kids(b):
    p,r=0,[]
    while p<len(b): t,s,e=der(b,p); r.append((t,b[s:e])); p=e
    return r
def digest_in(sig):
    sd=kids(kids(kids(sig)[0][1])[1][1])[0][1]
    for t,c in kids(sd):
        if t==0x30:
            k=kids(c)
            if k and k[0][0]==6:
                ind=kids(kids(k[1][1])[0][1]); dg=kids(ind[1][1]); return kids(dg[0][1])[0][1].hex(), dg[1][1]
def cab(d):
    so,ss=u32(d,44),u32(d,48); h=[b'']
    out=d[0:4]+d[8:34]+d[56:60]; idx=60; fl=u16(d,30); nf=u16(d,26)
    for f in (1,2):
        if fl&f:
            for _ in range(2):
                e=d.index(b'\0',idx)+1; out+=d[idx:e]; idx=e
    out+=d[idx:idx+8*nf]; idx+=8*nf
    return d[so:so+ss], out+d[idx:so]
class CFB:
    def __init__(s,d):
        s.d=d; s.ss=1<<u16(d,30); s.ms=1<<u16(d,32); nfat=u32(d,44); s.dir0=u32(d,48); s.cut=u32(d,56); mf0=u32(d,60); nmf=u32(d,64); df=u32(d,68); ndf=u32(d,72)
        fs=[u32(d,76+4*i) for i in range(109)]
        while df<0xFFFFFFFA: b=s.sec(df); q=struct.unpack('<%dI'%(s.ss//4),b); fs+=q[:-1]; df=q[-1]
        s.fat=[]
        for f in fs[:nfat]: s.fat+=struct.unpack('<%dI'%(s.ss//4),s.sec(f))
        s.mfat=[]
        b=s.chain(mf0); s.mfat=struct.unpack('<%dI'%(len(b)//4),b)
        D=s.chain(s.dir0); s.e=[D[i:i+128] for i in range(0,len(D),128)]
        s.mini=s.chain(u32(s.e[0],116))
    def sec(s,n): return s.d[(n+1)*s.ss:(n+2)*s.ss]
    def chain(s,n):
        o=[]
        while n<0xFFFFFFFA: o.append(s.sec(n)); n=s.fat[n]
        return b''.join(o)
    def data(s,i):
        e=s.e[i]; n=u32(e,120); st=u32(e,116)
        if not n: return b''
        if n>=s.cut: return s.chain(st)[:n]
        o=[]
        while st<0xFFFFFFFA: o.append(s.mini[st*s.ms:(st+1)*s.ms]); st=s.mfat[st]
        return b''.join(o)[:n]
    def name(s,i): e=s.e[i]; return e[:max(0,u16(e,64)-2)]
    def kids(s,i):
        r=[]; st=[u32(s.e[i],76)]
        while st:
            k=st.pop()
            if k==0xFFFFFFFF: continue
            r.append(k); st+=[u32(s.e[k],68),u32(s.e[k],72)]
        return r
SIG='\5DigitalSignature'.encode('utf-16le'); SIGX='\5MsiDigitalSignatureEx'.encode('utf-16le')
import functools
def cmpn(a,b):
    n=min(len(a),len(b)); x,y=a[:n],b[:n]
    return (x>y)-(x<y) or (1 if len(a)>len(b) else -1)
def msi(d):
    c=CFB(d); sig=ex=None
    for k in c.kids(0):
        if c.name(k)==SIG: sig=c.data(k)
        if c.name(k)==SIGX: ex=c.data(k)
    out=[]
    def walk(i,root):
        ks=sorted(c.kids(i),key=functools.cmp_to_key(lambda a,b:cmpn(c.name(a)+b'\0\0',c.name(b)+b'\0\0')))
        for k in ks:
            if root and c.name(k) in(SIG,SIGX): continue
            if c.e[k][66]==2: out.append(c.data(k))
            elif c.e[k][66]==1: walk(k,0)
        out.append(c.e[i][80:96])
    walk(0,1)
    return sig,(ex or b'')+b''.join(out),ex
if __name__=='__main__':
    for f in sys.argv[1:]:
        d=open(f,'rb').read()
        r=cab(d) if d[:4]==b'MSCF' else msi(d)
        o,dg=digest_in(r[0]); H={'2b0e03021a':'sha1','608648016503040201':'sha256','2a864886f70d0205':'md5'}[o]
        print(f.split('/')[-1],H,dg.hex(),hashlib.new(H,r[1]).hexdigest()==dg.hex(), 'ex' if len(r)>2 and r[2] else '')
