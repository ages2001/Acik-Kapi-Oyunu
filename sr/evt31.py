#!/usr/bin/env python3
"""evt31.py FILE.EVT [N] [WORD] : the last N records of a Windows NT event log file (with WORD in source or text)"""
import struct,sys,time
b=open(sys.argv[1],'rb').read(); N=int(sys.argv[2]) if len(sys.argv)>2 else 20; W=sys.argv[3].lower() if len(sys.argv)>3 else ''
i=0; L={}
while 1:
    i=b.find(b'LfLe',i+4)
    if i<0: break
    n=struct.unpack_from('<I',b,i-4)[0]
    if 60<n<16000 and len(b)>=i-4+n:
        r=b[i-4:i-4+n]; num,tg,tw,eid,ty,ns,cat=struct.unpack_from('<IIIIHHH',r,8); so=struct.unpack_from('<I',r,36)[0]; dl,do=struct.unpack_from('<II',r,48)
        src=r[56:].decode('utf-16-le','replace').split('\0')[0]; st=r[so:].decode('utf-16-le','replace').split('\0')[:ns]; L[num]=(tg,src,eid,ty,st,r[do:do+dl])
S=[(k,v) for k,v in sorted(L.items()) if W in (v[1]+' '.join(v[4])).lower()]
for k,v in S[-N:]: print(k,time.strftime('%m-%d %H:%M:%S',time.gmtime(v[0])),v[1],hex(v[2]),v[3],[s[:300] for s in v[4]],v[5][:56].hex(' ') if v[5] else '')
print(len(L),'records')
