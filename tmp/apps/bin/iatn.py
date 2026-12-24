#!/usr/bin/env python3
# iatn.py FILE VA... : the names of these import table slots of a PE file (reads only what it needs)
import struct,sys
f=open(sys.argv[1],'rb'); h=f.read(4096); pe=struct.unpack_from('<I',h,0x3c)[0]; n=struct.unpack_from('<H',h,pe+6)[0]; o=pe+24+struct.unpack_from('<H',h,pe+20)[0]; B=struct.unpack_from('<I',h,pe+52)[0]
S=[struct.unpack_from('<IIII',h,o+40*i+8) for i in range(n)]
def rd(rva,c):
    for vs,va,rs,rp in S:
        if va<=rva<va+max(vs,rs): f.seek(rp+rva-va); return f.read(c)
    return b'\0'*c
def z(rva): return rd(rva,200).split(b'\0')[0].decode('latin1')
w={int(a,16)-B for a in sys.argv[2:]}; d=struct.unpack_from('<I',h,pe+24+96+8)[0]
while 1:
    ilt,_,_,nm,iat=struct.unpack('<5I',rd(d,20))
    if not nm: break
    i=0
    while 1:
        v=struct.unpack('<I',rd((ilt or iat)+4*i,4))[0]
        if not v: break
        if iat+4*i in w: print(hex(B+iat+4*i),z(nm),'#%d'%(v&0xffff) if v>>31 else z(v+2))
        i+=1
    d+=20
