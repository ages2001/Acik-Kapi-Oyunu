import pefile,sys,struct
pe=pefile.PE(sys.argv[1],fast_load=True); pe.parse_data_directories([2])
want=[int(x) for x in sys.argv[2:]]
def wstr(d,p):
    if d[p:p+2]==b'\xff\xff': return '#%d'%struct.unpack('<H',d[p+2:p+4])[0],p+4
    s=''; 
    while True:
        c=struct.unpack('<H',d[p:p+2])[0]; p+=2
        if not c: return repr(s),p
        s+=chr(c)
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.id!=5: continue
    for n in t.directory.entries:
        if want and n.id not in want: continue
        for l in n.directory.entries:
            e=l.data.struct; d=pe.get_data(e.OffsetToData,e.Size); p=0
            ex=struct.unpack('<HH',d[:4])==(1,0xffff)
            if ex: hlp,exs,st,cnt,x,y,cx,cy=struct.unpack('<IIIHhhhh',d[4:26]); p=26
            else: st,exs,cnt,x,y,cx,cy=struct.unpack('<IIHhhhh',d[:18]); p=18
            m,p=wstr(d,p); c,p=wstr(d,p); ti,p=wstr(d,p); f=''
            if st&0x40:
                if ex: pt,wt,it,cs=struct.unpack('<HHBB',d[p:p+6]); p+=6; f,p=wstr(d,p); f='%d %s w%d i%d cs%d'%(pt,f,wt,it,cs)
                else: pt=struct.unpack('<H',d[p:p+2])[0]; p+=2; f,p=wstr(d,p); f='%d %s'%(pt,f)
            print('DIALOG%s %s lang %d style %08x ex %08x items %d %d,%d %dx%d menu %s class %s title %s font %s'%('EX' if ex else '',n.id or n.name,l.id,st,exs,cnt,x,y,cx,cy,m,c,ti,f))
            for i in range(cnt):
                p=(p+3)&~3
                if ex: h,exs,s,x,y,cx,cy,id=struct.unpack('<IIIhhhhI',d[p:p+24]); p+=24
                else: s,exs,x,y,cx,cy,id=struct.unpack('<IIhhhhH',d[p:p+18]); p+=18
                c,p=wstr(d,p); ti,p=wstr(d,p); k=struct.unpack('<H',d[p:p+2])[0]; p+=2+k
                print('   %-22s id %-6d %08x %08x %d,%d %dx%d %s'%({'#128':'BUTTON','#129':'EDIT','#130':'STATIC','#131':'LISTBOX','#132':'SCROLLBAR','#133':'COMBOBOX'}.get(c,c),id,s,exs,x,y,cx,cy,ti[:70]))
