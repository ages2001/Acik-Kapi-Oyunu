# vhdstream.py OUT.raw < dynamic VHD on stdin : writes a sparse raw disk without a second copy
import sys,struct
i=sys.stdin.buffer; o=open(sys.argv[1],'wb'); pos=0
def rd(n):
    global pos; b=b''
    while len(b)<n:
        x=i.read(n-len(b))
        if not x: break
        b+=x
    pos+=len(b); return b
def skip(to):
    while pos<to:
        if not rd(min(1<<20,to-pos)): raise SystemExit('short at %d'%pos)
f=rd(512); assert f[:8]==b'conectix'; size=struct.unpack('>Q',f[48:56])[0]; typ=struct.unpack('>I',f[60:64])[0]; hd=struct.unpack('>Q',f[16:24])[0]; assert typ==3,typ
skip(hd); h=rd(1024); assert h[:8]==b'cxsparse'; bat=struct.unpack('>Q',h[16:24])[0]; n,bs=struct.unpack('>II',h[28:36]); skip(bat); B=struct.unpack('>%dI'%n,rd(4*n))
bm=((bs//512+7)//8+511)//512*512; Z=bytes(4096); w=0
for off,k in sorted((b*512,k) for k,b in enumerate(B) if b!=0xFFFFFFFF):
    skip(off); m=rd(bm); d=rd(bs); base=k*bs
    for s in range(0,len(d),4096):
        c=d[s:s+4096]
        if c!=Z[:len(c)]: o.seek(base+s); o.write(c); w+=len(c)
o.truncate(size); print('size',size,'written',w,'blocks',sum(b!=0xFFFFFFFF for b in B))
