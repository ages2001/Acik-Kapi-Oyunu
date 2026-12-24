import struct,sys
sys.path.insert(0,'/tmp/os'); import impall
d=open('/tmp/os/ram.bin','rb').read()
imp={}
for k,v in impall.imports('/tmp/os/npp95.exe').items():
    for nm,i in v: imp[0x400000+i]=k+'!'+nm
ia=sorted(a for a in imp if 0x7d3000<=a<0x7d4000); print(len(ia),hex(ia[0]),hex(ia[-1]))
K=[a for a in ia if imp[a].startswith('KERNEL32')]
res=[]
for off in range(0,len(d),4096):
    n=0
    for a in K[:80]:
        v,=struct.unpack_from('<I',d,off+(a&0xfff))
        if 0xbff70000<=v<0xbffd8000: n+=1
    if n>50: res.append((off,n))
print([(hex(o),n) for o,n in res])
for o,n in res[:4]:
    for a in (0x7d3470,0x7d3450,0x7d3474,0x7d3478,0x7d346c,0x7d3468): print(hex(o),hex(a),imp.get(a),hex(struct.unpack_from('<I',d,o+(a&0xfff))[0]))
print('--- by module')
R={'KERNEL32':(0xbff70000,0xbffd8000),'USER32':(0xbff60000,0xbff6f000),'GDI32':(0xbff30000,0xbff55000),'REXSHIM':(0xb80000,0xe40000),'REXUNI':(0xb80000,0xe40000),'REXCORE':(0xb80000,0xe40000)}
best=[]
for off in range(0,len(d),4096):
    n=0
    for a in ia:
        m=imp[a].split('!')[0].split('.')[0].upper()
        if m in R:
            v,=struct.unpack_from('<I',d,off+(a&0xfff))
            if R[m][0]<=v<R[m][1]: n+=1
    if n>200: best.append((n,off))
best.sort(reverse=True); print([(n,hex(o)) for n,o in best[:10]])
for n,o in best[:2]:
    for a in ia:
        if 0x7d3440<=a<=0x7d34a0: print(hex(a),imp[a],hex(struct.unpack_from('<I',d,o+(a&0xfff))[0]))
