#!/usr/bin/env python3
"""fat16.py IMAGE [-c CLUSTER...] [-f NAME] : (read only) which file owns a cluster / the clusters of a file on the first FAT16 partition of a disk image; without options: a check (chains against sizes, clusters owned twice)"""
import struct,sys
a=sys.argv; f=open(a[1],'rb'); mbr=f.read(512); st=struct.unpack_from('<I',mbr,446+8)[0]
f.seek(st*512); b=f.read(512); bps,spc,res,nf,rde,ts,med,spf=struct.unpack_from('<HBHBHHBH',b,11)
fat0=st*512+res*bps; f.seek(fat0); fat=f.read(spf*bps); root=fat0+nf*spf*bps; data=root+rde*32; cs=spc*bps
def nxt(c): return struct.unpack_from('<H',fat,2*c)[0]
def chain(c):
    r=[]
    while 2<=c<0xfff8 and len(r)<70000: r.append(c); c=nxt(c)
    return r
own={}; bad=[]; files={}
def walk(path,ol):
    for o,n in ol:
        f.seek(o); d=f.read(n)
        for i in range(0,n,32):
            e=d[i:i+32]
            if e[0]==0: return
            if e[0]==0xe5 or e[11]==15 or e[11]&8: continue
            nm=(e[:8].rstrip()+(b'.'+e[8:11].rstrip() if e[8:11].strip() else b'')).decode('latin-1'); c=struct.unpack_from('<H',e,26)[0]; s=struct.unpack_from('<I',e,28)[0]
            if nm in('.','..'): continue
            ch=chain(c) if c else []; files[path+nm]=(s,ch)
            for x in ch:
                if x in own: bad.append((path+nm,own[x],x))
                else: own[x]=path+nm
            if not e[11]&16 and len(ch)!=(s+cs-1)//cs: print('size/chain',path+nm,s,len(ch))
            if e[11]&16: walk(path+nm+'/',[(data+(x-2)*cs,cs) for x in ch])
walk('/',[(root,rde*32)])
if '-c' in a:
    for x in a[a.index('-c')+1:]: c=int(x,0); print(c,own.get(c), files[own[c]][1].index(c) if c in own else '')
elif '-f' in a:
    for k,v in files.items():
        if k.split('/')[-1].upper()==a[a.index('-f')+1].upper(): print(k,v[0],v[1])
else: print('cluster size',cs,'files',len(files),'clusters',len(own),'twice',bad[:10])
