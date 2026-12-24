import struct,collections,sys
d=open('/tmp/os/ram.bin','rb').read()
best={}
for off in range(0,len(d),4096):
    w=struct.unpack('<1024I',d[off:off+4096])
    c=collections.Counter(x>>12 for x in w if 0xf70000<=x<0x1070000)
    if not c: continue
    n=sum(c.values())
    if n<200: continue
    v,k=c.most_common(1)[0]
    if v==0xffa and k<150: continue
    if v not in best or best[v][1]<k: best[v]=(off,k)
st=bytearray(0x100000); have=0
for v,(o,k) in best.items():
    if 0xf70<=v<0x1070: st[(v-0xf70)*4096:(v-0xf70+1)*4096]=d[o:o+4096]; have+=1
open('/tmp/os/stack.bin','wb').write(st); print(have,'of 256 pages')
