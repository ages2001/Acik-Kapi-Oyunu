import struct,itertools
d=bytearray(open('/tmp/games/g/mf2/st2.bin','rb').read()); M=0xffffffff
u=lambda a: struct.unpack_from('<I',d,a)[0]
def key(edx):
    b=0; e=0x34a
    while e>=0:
        if not b&1: b^=1
        b^=d[edx+e]; b=((b<<13)|(b>>19))&M; e-=1
    return b
K=key(0x26aa6); eax=0x3e004
base_rel=u(eax+0x3c)^K                      # after the xor (dword at 3e040)
print('key',hex(K),'rel before imports',hex(base_rel), 'eax+34:',(bytes(d[eax+0x34:eax+0x44])).hex())
def s(a): return d[a:d.index(0,a)].decode('latin1')
L=[]; esi=0x259c4; ecx=u(0x100)
while u(esi):
    t=u(esi); fn=[]
    while u(t): v=u(t); fn.append('#%d'%(v&0xffff) if v>>31 else s(v+2) if s(v+2) else s(v)); t+=4
    L.append((s(u(ecx+12)),fn,ecx)); esi+=4; ecx+=20
for n,f,e in L: print(n,len(f),f[:6])
def run(skip=(),low=()):
    rel=base_rel; cnt=0; tp=0x3e044; ebx=0x3e004
    for n,f,e in L:
        if n in skip: continue
        vs=[]
        for i,x in enumerate(f):
            cnt-=1; v=-1 if (n,i) in low or n in low else 1<<31
            if cnt<0:
                if tp<=e: v=tp; tp+=5
                cnt=tp&7
            vs.append(v)
        for v in vs:
            rel=(rel-(ebx<v))&M; rel=(rel-(v<e))&M; rel=((rel>>3)|(rel<<29))&M
    return rel
print('all found, above:',hex(run()),'  wanted 0xfffdfa93, on NT 3.1 0xff7ea508')
N=[x[0] for x in L]
for k in range(1,4):
    for c in itertools.combinations(N,k):
        if run(skip=c)==0xff7ea508: print('not loaded:',c)
