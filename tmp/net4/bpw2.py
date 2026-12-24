import gdb,struct,os,time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/bpw.out','w'); B=int(os.environ.get("BASE","0x3b260000"),16)
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
names={}
for a in os.environ['BPS'].split(','):
    n,a=a.split('='); a=int(a,16); a+=B if a<0x1000000 else 0; names[a]=n; gdb.execute("hbreak *0x%x"%a,to_string=True)
out.write('set\n'); out.flush()
for h in range(int(os.environ.get('MAXN','40'))):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write("stop %s\n"%e); break
    r={x:int(gdb.parse_and_eval("$"+x))&0xffffffff for x in('eip','eax','ebx','ecx','edx','esi','edi','ebp','esp')}
    out.write(names.get(r['eip'],'?')+' '+' '.join('%s=%08x'%k for k in r.items())+' le=%s\n'%u32((u32(0x7ffde018) or 0)+0x34))
    st=[u32(r['esp']+4*i) for i in range(400)]
    out.write('  '+' '.join('M+%x'%(x-B) for x in st if x and B+0x1000<x<B+0x7b3000)[:2600]+'\n'); out.flush()
gdb.execute("detach"); out.close()
