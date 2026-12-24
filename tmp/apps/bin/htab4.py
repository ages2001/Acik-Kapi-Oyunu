import os,sys,collections
exec(open('/tmp/apps/bin/htab.py').read().split("import json")[0])
def w(a,n): return struct.unpack('<%dI'%n,K.rd(a,4*n).ljust(4*n,b'\0'))
def tname(t):
    for o in range(0x20,0x80,4):
        L,X,B=struct.unpack('<HHI',K.rd(t+o,8).ljust(8,b'\0'))
        if 0<L<60 and L<=X and B>0x80000000:
            s=K.rd(B,L).decode('utf-16le','replace')
            if s.isascii() and s.isprintable() and s: return s
    return '?%x'%t
T=0xf6b96000; hist=collections.Counter(); names={}
want=[int(x,16) for x in sys.argv[1:]]
for i in range(1,0x348):
    e=w(T+16*i,4)
    if e[0]&1 or not e[0]: hist['free']+=1; k='free'
    else:
        h=w((e[0]&~7),4); t=h[3]; names.setdefault(t,tname(t)); k=names[t]; hist[k]+=1
    if i*4 in want: 
        o=e[0]&~7; body=w(o,1)[0]; print('%x'%(i*4),k,' '.join('%08x'%x for x in e),'body',' '.join('%x'%x for x in w(body,8)))
print(hist)
