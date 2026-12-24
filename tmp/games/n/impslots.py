"""impslots.py FILE : the import descriptors with their slots' addresses and names"""
import struct,sys
b=open(sys.argv[1],'rb').read(); pe=struct.unpack_from('<I',b,60)[0]; base=struct.unpack_from('<I',b,pe+52)[0]; ns=struct.unpack_from('<H',b,pe+6)[0]; o=pe+24+struct.unpack_from('<H',b,pe+20)[0]
S=[struct.unpack_from('<8sIIII',b,o+40*i) for i in range(ns)]
def off(r):
    for s in S:
        if s[2]<=r<s[2]+max(s[1],s[3]): return r-s[2]+s[4]
st=lambda r: b[off(r):b.index(b'\0',off(r))].decode('latin1')
i=off(struct.unpack_from('<I',b,pe+128)[0]); print('base %x'%base,[ (s[0].strip(b'\0').decode(),hex(s[2]),hex(s[1])) for s in S])
while struct.unpack_from('<I',b,i+12)[0]:
    u,ts,fc,nm,t=struct.unpack_from('<IIIII',b,i); print('==',st(nm),'INT %x IAT %x'%(u,t)); k=0
    while True:
        v=struct.unpack_from('<I',b,off(t if not u else u)+4*k)[0]
        if not v: break
        print('  %x %s'%(t+4*k, '#%d'%(v&0xffff) if v>>31 else st(v+2))); k+=1
    i+=20
