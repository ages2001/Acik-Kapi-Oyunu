d=open('/tmp/games/g/mf2/st2.bin','rb').read(); M=0xffffffff
def key(w,edx,n=0x34a):
    b=0; e=n; si=((w&~1)+1)&0xffff
    while e>=0:
        if not b&1: b^=si
        b^=d[edx+e]; b=((b<<13)|(b>>19))&M; e-=1
    return b
for t in (0xde921b6e,):
    for edx in (0x26aa6,):
        for w in range(0,65536,2):
            if key(w,edx)==t: print(hex(edx),'w',hex(w))
        break_=0
