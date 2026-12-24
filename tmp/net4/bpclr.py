import gdb,struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/bpclr.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
N={}; C={}
for i,l in enumerate(open('/tmp/net4/bps.txt')): gdb.execute("hbreak *0x"+l.strip(),to_string=True); N[int(l,16)]=i+1
out.write('set\n'); out.flush()
for h in range(400):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write("stop %s\n"%e); break
    r={x:int(gdb.parse_and_eval("$"+x))&0xffffffff for x in('eip','eax','ebx','ecx','edx','esi','edi','ebp','esp')}
    out.write('HIT '+' '.join('%s=%08x'%k for k in r.items())+'\n'); f=r['ebp']
    for i in range(14):
        ra=u32(f+4); 
        if not ra: break
        out.write('  ret %08x  args %s\n'%(ra,' '.join('%08x'%(u32(f+8+4*k) or 0) for k in range(5)))); f=u32(f)
        if not f: break
    out.flush(); e=r['eip']; C[e]=C.get(e,0)+1
    if C[e]>=(4 if e not in(0x791721a7,) else 1): gdb.execute('delete %d'%N[e])
gdb.execute("detach"); out.close()
