import gdb,struct,time
gdb.execute('set pagination off'); gdb.execute('set architecture i386'); gdb.execute('target remote /home/claude/vm/T35/gdb.sock')
inf=gdb.selected_inferior()
def d(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
def base(a):
    a&=~0xfff
    for i in range(200):
        try: b=bytes(inf.read_memory(a,2))
        except Exception: return None
        if b==b'MZ':
            pe=d(a+0x3c)
            if pe and pe<0x1000 and d(a+pe)==0x4550: return a,d(a+pe+8)
        a-=0x1000
gdb.execute('hbreak *0x8011612a'); n=0
while n<2:
    gdb.execute('continue'); n+=1
    r=lambda x:int(gdb.parse_and_eval('$'+x))&0xffffffff
    esp=r('esp'); s=d(esp+8)
    nm=''
    if s: l=d(s)&0xffff; nm=bytes(inf.read_memory(d(s+4),l)).decode('utf-16le','replace')
    print('HIT',n,hex(d(esp+4)),nm,'cr3',r('cr3') if 0 else '')
    seen={}
    for i in range(0,0):
        v=d(esp+4*i)
        if v is None: break
        if v>=0x80000000:
            k=v>>12
            code=None
            try: c=bytes(inf.read_memory(v-6,6)); code=(c[1]==0xe8 or c[0]==0xff or c[3]==0xff or c[4]==0xff)
            except Exception: pass
            if code:
                b=seen.get(v>>16) or base(v); 
                if b: seen[v>>16]=b; print('  +%03x %08x base %08x ts %08x rva %05x'%(4*i,v,b[0],b[1],v-b[0]))
        elif i>20 and 0x10000<v<0x7fffffff:
            pass
    kpcr=0xffdff000; th=d(kpcr+0x124); 
    print('thread',hex(th))

    top=None
    for off in range(0x10,0x40,4):
        t=d(th+off)
        if t and (t&0xfff)==0 and esp<t<esp+0x4000: top=t
    for a in range((top or esp+0x1000)-4,esp,-4):
        if d(a)==0x1b and d(a+12) in(0x23,0x20) :
            us=d(a+8); eip=d(a-4); print('user eip',hex(eip),'esp',hex(us)); st=[d(us+4*q) or 0 for q in range(90)]
            print('   ',' '.join('%x'%x for x in st))
            for x in st:                       # OBJECT_ATTRIBUTES / names
                for y in (x,):
                    try: b=bytes(inf.read_memory(y,120))
                    except Exception: continue
                    t=b.decode('utf-16le','ignore').split(chr(0))[0]
                    if len(t)>6 and all(32<=ord(c)<127 for c in t): print('    W',hex(y),t)
                    t=b.split(b'\0')[0]
                    if len(t)>6 and all(32<=c<127 for c in t): print('    A',hex(y),t.decode())
            break
gdb.execute('delete'); gdb.execute('detach')
