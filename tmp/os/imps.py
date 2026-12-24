# imps.py FILE NAME... : where a prepared file's imports end (the last descriptor of a slot counts)
import struct,sys
f=sys.argv[1]; d=open(f,'rb').read(); pe=struct.unpack('<I',d[60:64])[0]; n,=struct.unpack('<H',d[pe+6:pe+8]); o,=struct.unpack('<H',d[pe+20:pe+22])
sec=[struct.unpack('<8sIIII',d[pe+24+o+40*i:pe+24+o+40*i+24]) for i in range(n)]
off=lambda r: next((ro+r-va for nm,vs,va,rs,ro in sec if va<=r<va+max(vs,rs)),None)
p=off(struct.unpack('<I',d[pe+128:pe+132])[0]); out={}
while 1:
    a,b,c,nm,ft=struct.unpack('<5I',d[p:p+20])
    if not nm: break
    dll=d[off(nm):off(nm)+40].split(b'\0')[0].decode(); q=off(a or ft); k=0
    while 1:
        t,=struct.unpack('<I',d[q+4*k:q+4*k+4])
        if not t: break
        name='#%d'%(t&0xffff) if t>>31 else d[off(t)+2:off(t)+80].split(b'\0')[0].decode()
        out[ft+4*k]=(dll,name); k+=1
    p+=20
for a,(dl,nm) in sorted(out.items()):
    if nm in sys.argv[2:]: print(dl,nm)
