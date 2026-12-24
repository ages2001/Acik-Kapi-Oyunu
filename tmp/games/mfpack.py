# list / extract the runtime pack behind a Multimedia Fusion 2 program (analysis only)
import struct, sys, zlib, os
f=open(sys.argv[1],'rb'); out=sys.argv[2] if len(sys.argv)>2 else None
off=364544; f.seek(off); h=f.read(32)
assert h[:8]==b'wwwwI\x87G\x12', h[:8]
hs,ds,ver,_,_,n=struct.unpack('<IIIIII',h[8:32]); print('header',hs,'data',ds,'ver',hex(ver),'files',n)
p=off+32
for i in range(n):
    f.seek(p); l=struct.unpack('<H',f.read(2))[0]; name=f.read(l*2).decode('utf-16le'); bingo=struct.unpack('<I',f.read(4))[0]; sz=struct.unpack('<I',f.read(4))[0]; b=f.read(sz)
    try: u=zlib.decompress(b)
    except Exception as e: u=b
    print('%-28s bingo %d packed %d size %d'%(name,bingo,sz,len(u)))
    if out: open(os.path.join(out,os.path.basename(name.replace('\\','/'))),'wb').write(u)
    p=f.tell()
f.seek(p); print('after pack',hex(p),f.read(32))
