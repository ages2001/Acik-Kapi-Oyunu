import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/V/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/w/cp.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
gdb.execute("hbreak *0x43d287c6",to_string=True); gdb.execute("hbreak *0x43d2882e",to_string=True); out.write('set\n'); out.flush(); n=0
while n<20:
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    n+=1; e=R('eip')
    out.write('at %x '%e+' '.join('%s=%08x'%(r,R(r)) for r in 'eax ebx ecx edx esi edi ebp esp'.split())+'\n')
    sp=R('esp'); bp=R('ebp')
    out.write('  bp chain: ')
    b=bp
    for k in range(12):
        x=u32(b); y=u32(b+4)
        if not x or y is None: break
        out.write('%x '%y); b=x
    out.write('\n  stack: '+' '.join('%x'%(u32(sp+4*i) or 0) for i in range(100))+'\n'); out.flush()
    if e==0x43d2882e and R('esi')<0x10000: break
gdb.execute("delete"); gdb.execute("detach"); out.close()
