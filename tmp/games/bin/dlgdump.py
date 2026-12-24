import pefile,struct,sys
def sz(d,o):
    v=struct.unpack_from('<H',d,o)[0]
    if v==0xFFFF: return '#%d'%struct.unpack_from('<H',d,o+2)[0],o+4
    s=''
    while v:
        s+=chr(v); o+=2; v=struct.unpack_from('<H',d,o)[0]
    return s,o+2
def dump(d,name):
    ver,sig=struct.unpack_from('<HH',d,0); o=0
    ex = ver==1 and sig==0xFFFF
    if ex: hid,exs,st,n,x,y,cx,cy=struct.unpack_from('<IIIHhhhh',d,4); o=26
    else: st,exs,n,x,y,cx,cy=struct.unpack_from('<IIHhhhh',d,0); o=18
    m,o=sz(d,o); c,o=sz(d,o); t,o=sz(d,o); f=''
    if st&0x40:
        pt=struct.unpack_from('<H',d,o)[0]; o+=2
        if ex: o+=4
        f,o=sz(d,o); f='%d %s'%(pt,f)
    print('DIALOG %s ex=%d style=%08x exs=%08x %d,%d %dx%d menu=%s class=%s "%s" font=%s'%(name,ex,st,exs,x,y,cx,cy,m,c,t,f))
    for i in range(n):
        o=(o+3)&~3
        if ex: hid,exs,st,x,y,cx,cy,id=struct.unpack_from('<IIIhhhhI',d,o); o+=24
        else: st,exs,x,y,cx,cy,id=struct.unpack_from('<IIhhhhH',d,o); o+=18
        c,o=sz(d,o); t,o=sz(d,o); e=struct.unpack_from('<H',d,o)[0]; o+=2+e
        print('  %5d %-22s st=%08x ex=%08x %4d,%4d %4dx%-4d "%s"'%(id,c,st,exs,x,y,cx,cy,t))
p=pefile.PE(sys.argv[1],fast_load=True); p.parse_data_directories([2])
for t in p.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.id==5:
        for n in t.directory.entries:
            e=n.directory.entries[0].data.struct
            if len(sys.argv)<3 or str(n.id) in sys.argv[2:]: dump(p.get_data(e.OffsetToData,e.Size),n.id or n.name)
