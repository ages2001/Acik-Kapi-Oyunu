import struct,sys,re,collections
hdr=open(sys.argv[1],encoding='latin-1').read(); f=sys.argv[2]; dll=sys.argv[3].lower()
om=[(int(b),c) for a,b,c in re.findall(r'\{\s*"([^"]+)"\s*,\s*(\d+)\s*,\s*"([^"]+)"',hdr) if a.lower().split('.')[0]==dll]
d=open(f,'rb').read(); pe=struct.unpack('<I',d[0x3c:0x40])[0]
n,=struct.unpack('<H',d[pe+6:pe+8]); o,=struct.unpack('<H',d[pe+20:pe+22])
sec=[struct.unpack('<8sIIII',d[pe+24+o+40*i:pe+24+o+40*i+24]) for i in range(n)]
def off(r):
    for nm,vs,va,rs,ro in sec:
        if va<=r<va+max(vs,rs): return ro+r-va
ed,=struct.unpack('<I',d[pe+24+96:pe+28+96]); e=off(ed)
base,nf,nn,af,an,ao=struct.unpack('<IIIIII',d[e+16:e+40])
fn=struct.unpack('<%dI'%nf,d[off(af):off(af)+4*nf]); na=struct.unpack('<%dI'%nn,d[off(an):off(an)+4*nn]); no=struct.unpack('<%dH'%nn,d[off(ao):off(ao)+2*nn])
names={}
for a,b in zip(na,no): s=off(a); names[b+base]=d[s:d.index(b'\0',s)].decode()
c=collections.Counter(fn)
for k,nm in sorted(set(om)):
    if k<base or k>=base+nf or not fn[k-base]: print(k,nm,'-- absent'); continue
    r=fn[k-base]; s=off(r); b=d[s:s+10] if s else b''
    print(k,nm,'| host:',names.get(k,''),hex(r),b.hex(),'shared by %d'%c[r] if c[r]>1 else '')
