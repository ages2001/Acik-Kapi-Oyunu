#!/usr/bin/env python3
# n2fmany.py FOLDER N - the files that N2FTEST MANY made, copied out of a volume image: every name and every byte.  Retro Driver Consortium, GPL-2.0
import os,sys
d,n=sys.argv[1],int(sys.argv[2]); bad=0; seen=set()
for r,_,f in os.walk(d): seen|={os.path.relpath(os.path.join(r,x),d) for x in f}
for i in range(n):
    p='Folder number %03d/Small file %05d with a long name.data'%(i//100,i); s=(i*2654435761+1)&0xffffffff; b=bytearray()
    for k in range((i*37+(i//7)*211)%9000): s=(s*1103515245+12345)&0xffffffff; b.append((s>>16)&255)
    if p not in seen: bad+=1; print('missing',p) if bad<6 else None; continue
    seen.discard(p)
    if open(os.path.join(d,p),'rb').read()!=bytes(b): bad+=1; print('differs',p) if bad<6 else None
print('%d of %d right, %d others'%(n-bad,n,len(seen)))
