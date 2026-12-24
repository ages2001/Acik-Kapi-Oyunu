import struct,sys
d=open('/tmp/os/ram.bin','rb').read(); f=open('/tmp/os/npp95.exe','rb').read()
pg=f[0x3d2400:0x3d3400]
import re
key=pg[0x470:0x480]
o=-1; r=[]
while 1:
    o=d.find(key,o+1)
    if o<0: break
    b=(o-0x470)
    if b%4096==0: r.append((hex(b),sum(1 for i in range(0,4096,4) if d[b+i:b+i+4]==pg[i:i+4])))
    else: r.append(('file cache?',hex(o)))
print('pages with the unbound table:',r)
# last part of the page (after the import table) as key for the bound one
key=pg[0xb00:0xb40]; o=-1; r=[]
while 1:
    o=d.find(key,o+1)
    if o<0: break
    b=o-0xb00
    if b%4096==0:
        same=sum(1 for i in range(0,0xa1c,4) if d[b+i:b+i+4]==pg[i:i+4]); r.append((hex(b),'unbound slots',same,'of',0xa1c//4, hex(struct.unpack_from('<I',d,b+0x470)[0]), hex(struct.unpack_from('<I',d,b+0x450)[0]), hex(struct.unpack_from('<I',d,b)[0])))
    else: r.append(('unaligned',hex(o)))
print('pages with that part of .rdata:',r)
