import pefile,struct,sys
pe=pefile.PE(sys.argv[1]); d=pe.get_memory_mapped_image()
def sz(p):
    v=struct.unpack_from('<H',b,p)[0]
    if v==0: return p+2,''
    if v==0xFFFF: return p+4,'#%d'%struct.unpack_from('<H',b,p+2)[0]
    q=p
    while b[q:q+2]!=b'\0\0': q+=2
    return q+2,b[p:q].decode('utf-16le')
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.id!=5: continue
    for e in t.directory.entries:
        if len(sys.argv)>2 and str(e.id)!=sys.argv[2]: continue
        r=e.directory.entries[0].data.struct; b=d[r.OffsetToData:r.OffsetToData+r.Size]
        ex=struct.unpack_from('<HH',b)==(1,0xFFFF)
        if ex: h,exs,st,n,x,y,cx,cy=struct.unpack_from('<IIIHhhhh',b,4); p=26
        else: st,exs,n,x,y,cx,cy=struct.unpack_from('<IIHhhhh',b); p=18
        p,m=sz(p); p,c=sz(p); p,ti=sz(p); f=''
        if st&0x40: pt=struct.unpack_from('<H',b,p)[0]; p+=6 if ex else 2; p,f=sz(p); f='%s %d'%(f,pt)
        print('dialog',e.id,'ex' if ex else '','style %08x ex %08x'%(st,exs),x,y,cx,cy,repr(ti),f,n,'controls')
        for i in range(n):
            p=(p+3)&~3
            if ex: h,xs,s,X,Y,W,H,I=struct.unpack_from('<IIIhhhhI',b,p); p+=24
            else: s,xs,X,Y,W,H,I=struct.unpack_from('<IIhhhhH',b,p); p+=18
            p,c=sz(p); p,tx=sz(p); k=struct.unpack_from('<H',b,p)[0]; p+=2+k
            print('  id %5d %-10s %08x ex %08x  %d,%d %dx%d %r'%(I,c,s,xs,X,Y,W,H,tx))
