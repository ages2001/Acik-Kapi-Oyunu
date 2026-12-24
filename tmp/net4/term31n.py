import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/term.out','w')
def rd(a,n):
    try: return bytes(inf.read_memory(a,n))
    except Exception: return None
def u32(a):
    b=rd(a,4); return struct.unpack('<I',b)[0] if b else None
N={}
for a in os.environ['BPS'].split(','):
    n,a=a.split('='); N[int(a,16)]=n; gdb.execute("hbreak *0x"+a,to_string=True)
out.write('set\n'); out.flush()
def mods(teb):
    m=[]; peb=u32(teb+0x30); ldr=u32(peb+0xc) if peb else None
    if not ldr: return m
    h=ldr+0xc; e=u32(h); n=0
    while e and e!=h and n<90:
        b=u32(e+0x18); ln=rd(e+0x2c,8); nm='?'
        if ln:
            L,M,B=struct.unpack('<HHI',ln); x=rd(B,min(L,120)); nm=x.decode('utf-16le','replace') if x else '?'
        m.append((b or 0,u32(e+0x20) or 0,nm)); e=u32(e); n+=1
    return m
for h in range(int(os.environ.get('MAXN','400'))):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write("stop %s\n"%e); break
    eip=int(gdb.parse_and_eval("$eip"))&0xffffffff; esp=int(gdb.parse_and_eval("$esp"))&0xffffffff
    a=[u32(esp+4*i) or 0 for i in range(6)]
    teb=None
    for p in range(0x7ffde000,0x7ffa0000,-0x1000):
        if u32(p+0x18)==p and (u32(p+8) or 0)<=esp<(u32(p+4) or 0): teb=p; break
    pid=u32(teb+0x20) if teb else 0; tid=u32(teb+0x24) if teb else 0
    out.write('%s pid %s tid %s args %s\n'%(N.get(eip,hex(eip)),pid,tid,' '.join('%08x'%x for x in a[1:])))
    if N.get(eip,'').startswith('Nt') or os.environ.get('ALL'):
        m=mods(teb) if teb else []; k=0
        for i in range(700):
            v=u32(esp+4*i)
            if v is None: break
            for b,s,n in m:
                if b<v<b+s: out.write('   +%x %s+%x\n'%(4*i,n,v-b)); k+=1; break
            if k>45: break
        if 'M' in os.environ and k: pass
    out.flush()
gdb.execute("detach"); out.close()
