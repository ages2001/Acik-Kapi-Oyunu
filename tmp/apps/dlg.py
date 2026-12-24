# dlg.py FILE [ID] : the dialog templates of a PE file, readable
import pefile,struct,sys
p=pefile.PE(sys.argv[1],fast_load=True); p.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])
want=sys.argv[2] if len(sys.argv)>2 else None
def u16(b,o): return struct.unpack_from('<H',b,o)[0]
def sz(b,o):
    if u16(b,o)==0xffff: return '#%d'%u16(b,o+2),o+4
    s=''
    while u16(b,o): s+=chr(u16(b,o)); o+=2
    return s,o+2
C={0x80:'Button',0x81:'Edit',0x82:'Static',0x83:'ListBox',0x84:'ScrollBar',0x85:'ComboBox'}
for t in p.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.id!=5: continue
    for e in t.directory.entries:
        nm=str(e.name) if e.name else str(e.id)
        if want and nm!=want: continue
        l=e.directory.entries[0]; b=p.get_data(l.data.struct.OffsetToData,l.data.struct.Size)
        ex=u16(b,0)==1 and u16(b,2)==0xffff
        if ex: h,xs,st,n,x,y,w,hh=struct.unpack_from('<IIIHhhhh',b,4); o=26
        else: st,xs,n,x,y,w,hh=struct.unpack_from('<IIHhhhh',b,0); o=18
        m,o=sz(b,o); c,o=sz(b,o); ti,o=sz(b,o); f=''
        if st&0x40:
            f='%d'%u16(b,o); o+=2
            if ex: f+=' w%d i%d'%(u16(b,o),b[o+2]); o+=4
            s,o=sz(b,o); f+=' '+s
        print('DIALOG%s %s st %08x ex %08x %d,%d %dx%d menu %s class %s "%s" font %s'%('EX' if ex else '',nm,st,xs,x,y,w,hh,m,c,ti,f))
        for i in range(n):
            o=(o+3)&~3
            if ex: hp,xs,st,x,y,w,hh,id=struct.unpack_from('<IIIhhhhI',b,o); o+=24
            else: st,xs,x,y,w,hh,id=struct.unpack_from('<IIhhhhH',b,o); o+=18
            c,o=sz(b,o); ti,o=sz(b,o); k=u16(b,o); o+=2+k
            if c[0]=='#': c=C.get(int(c[1:]),c)
            print('   %-8s id %-5d st %08x ex %08x %4d,%-4d %4dx%-4d %r'%(c,id&0xffffffff,st,xs,x,y,w,hh,ti))
