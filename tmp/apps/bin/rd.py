# rd.py FILE BASE ADDR COUNT : dwords of a PE file at a virtual address
import struct,sys
d=open(sys.argv[1],'rb').read(); B=int(sys.argv[2],16); a=int(sys.argv[3],16)-B; c=int(sys.argv[4],0)
pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; o=pe+24+struct.unpack_from('<H',d,pe+20)[0]
for i in range(n):
    vs,va,rs,rp=struct.unpack_from('<IIII',d,o+i*40+8)
    if va<=a<va+rs:
        for k in range(0,c,8): print('%08x: '%(B+a+k*4)+' '.join('%08x'%x for x in struct.unpack_from('<%dI'%min(8,c-k),d,rp+a-va+k*4)))
