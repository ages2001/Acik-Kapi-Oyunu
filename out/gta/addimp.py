#!/usr/bin/env python3
"""addimp.py IN.EXE OUT.EXE TITLE LIST.json : adds a second import table (LIST: {"imports":{dll:[names]},"runtime":{dll:[names]}}) to IN.EXE's own"""
import sys,struct,json
b=bytearray(open(sys.argv[1],'rb').read()); L=json.load(open(sys.argv[4])); o=struct.unpack_from('<I',b,60)[0]; n=struct.unpack_from('<H',b,o+6)[0]; opt=o+24; so=opt+struct.unpack_from('<H',b,o+20)[0]
sa,fa=struct.unpack_from('<II',b,opt+32); S=[struct.unpack_from('<IIII',b,so+40*i+8) for i in range(n)]
def off(r):
    for vs,va,rs,ro in S:
        if va<=r<va+max(vs,rs): return r-va+ro
va=(max(v+max(s,r) for s,v,r,_ in S)+sa-1)//sa*sa; al=lambda x,a:(x+a-1)//a*a
r=struct.unpack_from('<I',b,opt+96+8)[0]; q=off(r); own=[]
while struct.unpack_from('<I',b,q+12)[0]: own.append(bytes(b[q:q+20])); q+=20
imp=[(d,f) for d,f in L['imports'].items() if f]; dt=20*(len(own)+len(imp)+1); body=bytearray(dt); info=[]
for d,f in imp:
    names=[]
    for x in f:
        if x.startswith('#'): names.append(0x80000000|int(x[1:]))
        else:
            if len(body)%2: body+=b'\0'
            names.append(va+len(body)); body+=b'\0\0'+x.encode('latin-1')+b'\0'
    dn=va+len(body); body+=d.encode()+b'\0'
    while len(body)%4: body+=b'\0'
    t0=va+len(body); body+=struct.pack('<%dI'%(len(names)+1),*names,0); t1=va+len(body); body+=struct.pack('<%dI'%(len(names)+1),*names,0); info.append((d,t0,dn,t1,len(names)))
for i,x in enumerate(own): body[20*i:20*i+20]=x
for i,(d,t0,dn,t1,k) in enumerate(info): struct.pack_into('<5I',body,20*(len(own)+i),t0,0,0,dn,t1)
txt=sys.argv[3].encode()+b'\0'+b''.join(('@%s %x %d'%(d,t1,k)).encode()+b'\0' for d,_,_,t1,k in info)+b''.join(('!'+d).encode()+b'\0'+b''.join(x.encode()+b'\0' for x in f)+b'\0' for d,f in L['runtime'].items() if f)+b'\0\0'
def add(name,data,va,ch):
    global b,n
    while len(b)%fa: b+=b'\0'
    raw=len(b); d=bytes(data)+b'\0'*(al(len(data),fa)-len(data)); b+=d
    struct.pack_into('<8sIIIIIIHHI',b,so+40*n,name,len(data),va,len(d),raw,0,0,0,0,ch); n+=1; struct.pack_into('<H',b,o+6,n)
    struct.pack_into('<I',b,opt+56,al(va+len(data),sa))
assert so+40*(n+2)<=min(r for _,_,_,r in S if r)
add(b'.gameimp',body,va,0xC0000040); add(b'.names',txt,al(va+len(body),sa),0x40000040)
struct.pack_into('<II',b,opt+96+8,va,dt); struct.pack_into('<II',b,opt+96+12*8,0,0); struct.pack_into('<I',b,opt+64,0)
open(sys.argv[2],'wb').write(b); print(sys.argv[2],len(b),'imports',sum(x[4] for x in info),'of',len(info),'DLLs, run time',sum(len(f) for f in L['runtime'].values()))
