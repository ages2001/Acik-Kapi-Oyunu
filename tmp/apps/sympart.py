def rd(a,n):
    while n>0:
        try: return bytes(inf.read_memory(a,n))
        except Exception: n//=2
    return b''
def u32(a):
    b=rd(a,4); return struct.unpack('<I',b)[0] if len(b)==4 else 0
def reg(r): return int(gdb.parse_and_eval('$'+r))&0xffffffff
def peb(): return u32(reg('fs_base')+0x30)
def mods():
    r=[]; head=u32(peb()+0xc)+0xc; e=u32(head); k=0
    while e and e!=head and k<220:
        base=u32(e+0x18); ln=u32(e+0x2c)&0xffff
        if base: r.append((base,u32(base+u32(base+0x3c)+0x50),rd(u32(e+0x30),min(ln,80)).decode('utf-16le','replace')))
        e=u32(e); k+=1
    return sorted(r)
def user():
    for q in range(3000):
        if reg('eip')<0x80000000 and len(mods())>5: return True
        gdb.execute("stepi 97",to_string=True)
    return False
class Sym:
    def __init__(s, mod, dll, mp):
        d=open(dll,'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]; oh=struct.unpack_from('<H',d,pe+20)[0]
        s.img=bytearray(struct.unpack_from('<I',d,pe+24+56)[0]+0x1000)
        s.secs=[]; ib=struct.unpack_from('<I',d,pe+24+28)[0]
        for i in range(n):
            o=pe+24+oh+40*i; vs,va,rs,ro=struct.unpack_from('<IIII',d,o+8); s.img[va:va+min(rs,len(d)-ro)]=d[ro:ro+rs]; s.secs.append((va,vs))
        s.img=bytes(s.img); s.syms=[]
        for l in open(mp,errors='replace'):
            m=re.match(r'^([0-9a-f]{8})[*+ ]*\s+(\S+)',l)
            if m and int(m.group(1),16)>=0x1000000: s.syms.append((int(m.group(1),16)-ib,m.group(2)))
        s.syms.sort(); s.base=[b for b,z,n in mods() if n.upper()==mod][0]
    def name(s,rva):
        r=None
        for a,n in s.syms:
            if a>rva: break
            r=(a,n)
        return '%s+%x'%(r[1],rva-r[0]) if r else '?'
    def find(s,off):
        # look for the code around off (guest) in the current build, relocated dwords ignored by trying windows
        for lo,hi in ((-24,8),(-40,-12),(-16,16),(4,36),(-12,4),(12,30),(20,40),(-60,-40)):
            c=rd(s.base+off+lo,hi-lo)
            if len(c)<hi-lo: continue
            k=s.img.find(c)
            if k>=0 and s.img.find(c,k+1)<0: return s.name(k-lo)
        # with a wildcard for 4-byte operands
        c=rd(s.base+off-48,64)
        best=None
        import itertools
        for step in range(0,40,2):
            k=s.img.find(c[step:step+10])
            while k>=0:
                m=sum(1 for x,y in zip(c,s.img[k-step:k-step+64]) if x==y)
                if best is None or m>best[0]: best=(m,k-step+48)
                k=s.img.find(c[step:step+10],k+1)
        return '%s (%d/64)'%(s.name(best[1]),best[0]) if best else '?'
if user():
    S=Sym('REXSHIM.DLL',REPO+'/bin/x86/REXSHIM.dll',REPO+'/build/obj/REXSHIM.map')
    for a in os.environ['SYMS'].split(): print(a,S.find(int(a,16)))
