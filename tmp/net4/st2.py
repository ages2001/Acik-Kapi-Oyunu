import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/st2.out','w')
lo,hi=[int(x,16) for x in os.environ['RNG'].split('-')]
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
gdb.execute("hbreak *0x"+os.environ['BP'],to_string=True); out.write('set\n'); out.flush()
for h in range(int(os.environ.get('MAXN','20'))):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write("stop %s\n"%e); break
    esp=int(gdb.parse_and_eval("$esp"))&0xffffffff
    out.write('HIT esp=%x teb=%s %s\n'%(esp,hex(u32(0x7ffde018) or 0),hex(u32(0x7ffdd018) or 0)))
    k=0
    for i in range(1500):
        v=u32(esp+4*i)
        if v is None: break
        if lo<=v<hi: out.write(' +%x:%x'%(4*i,v-lo)); k+=1
        if k>70: break
    out.write('\n'); out.flush()
gdb.execute("detach"); out.close()
