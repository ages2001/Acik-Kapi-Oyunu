import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/bp3.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
for a in os.environ['BPS'].split(','): gdb.execute("hbreak *0x"+a,to_string=True)
out.write('set\n'); out.flush()
for h in range(int(os.environ.get('MAXN','200'))):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write("stop %s\n"%e); break
    r={x:int(gdb.parse_and_eval("$"+x))&0xffffffff for x in('eip','eax','ebx','ecx','edx','esi','edi','ebp','esp')}
    out.write('HIT '+' '.join('%s=%08x'%k for k in r.items())+' le=%s\n'%u32((u32(0x7ffde018) or 0)+0x34)); 
    st=[u32(r['esp']+4*i) for i in range(300)]
    k=[x for x in st if x and 0x79140000<x<0x79800000]
    out.write('  '+' '.join('M+%x'%(x-0x79140000) for x in k[:40])+'\n'); out.flush()
gdb.execute("detach"); out.close()
