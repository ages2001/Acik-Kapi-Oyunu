"""vs.py EXE VA... : text at these addresses; import names for IAT addresses"""
import struct,sys
b=open(sys.argv[1],'rb').read(); pe=struct.unpack_from('<I',b,60)[0]; base=struct.unpack_from('<I',b,pe+52)[0]; ns=struct.unpack_from('<H',b,pe+6)[0]; o=pe+24+struct.unpack_from('<H',b,pe+20)[0]
S=[struct.unpack_from('<8sIIII',b,o+40*i) for i in range(ns)]
def off(r):
    for n,vs,v,rs,rp in S:
        if v<=r<v+rs: return r-v+rp
I={}; i=off(struct.unpack_from('<I',b,pe+128)[0])
while struct.unpack_from('<I',b,i+12)[0]:
    t=struct.unpack_from('<I',b,i+16)[0]; u=struct.unpack_from('<I',b,i)[0] or t; k=0
    while True:
        v=struct.unpack_from('<I',b,off(u)+4*k)[0]
        if not v: break
        I[base+t+4*k]=b[off(v)+2:b.index(b'\0',off(v)+2)].decode() if v<0x80000000 else '#%d'%(v&0xffff); k+=1
    i+=20
for a in sys.argv[2:]:
    a=int(a,16); q=off(a-base); print('%x'%a, I.get(a) or (b[q:q+80].split(b'\0')[0] if q else None))
