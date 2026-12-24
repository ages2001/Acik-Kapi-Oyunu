import gdb,struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/bp2.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
def ws(a,n=300):
    try: return bytes(inf.read_memory(a,n)).decode('utf-16le','replace').split('\0')[0]
    except Exception: return '?'
A=dict(create=0x794b945c, setv=0x794b94e2, commit=0x794add55, ref=0x794add97)
for a in A.values(): gdb.execute("hbreak *0x%x"%a,to_string=True)
out.write('set\n'); out.flush(); bad=0
for h in range(4000):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write("stop %s\n"%e); break
    r={x:int(gdb.parse_and_eval("$"+x))&0xffffffff for x in('eip','eax','ebx','ecx','edx','esi','edi','ebp','esp')}
    e=r['eip']; n=[k for k,v in A.items() if v==e]; n=n[0] if n else '?'
    out.write('%s eax=%08x\n'%(n,r['eax']))
    if n=='create': out.write('   key %s\n'%ws(u32(r['ebp']-0x218) or 0))
    if n=='setv': out.write('   value %s ebx %x\n'%(ws(r['ebp']-0x210),r['ebx']))
    if r['eax']: out.write('   '+' '.join('%s=%08x'%k for k in r.items())+'\n'); bad+=1
    out.flush()
    if bad>12: break
gdb.execute("detach"); out.close()
