import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/V/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/w/cd.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
def B(a): gdb.execute("hbreak *0x%x"%a,to_string=True)
B(0x79fda420); B(0x7a0039f7); B(0x79fd9f9a); out.write('set\n'); out.flush(); n=0
while n<8:
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    n+=1; sp=R('esp'); a=[u32(sp+4*i) for i in range(4)]; b=a[1]; sz=None
    if b and u32(b) and (u32(b)&0xffff)==0x5a4d: sz=u32(b+u32(b+0x3c)+0x50)
    out.write('cordllmain ret=%s inst=%s reason=%s size=%s\n'%tuple(hex(x) if x is not None else None for x in (a[0],b,a[2],sz))); out.flush()
    out.write('  eip %x eax %x\n'%(R('eip'),R('eax')))
    if 0:
        ret=a[0]; L=[int(x,16) for x in os.environ['PTS'].split(',')]
        for x in L[:3]: B(x)
        for k in range(12):
            gdb.execute("continue",to_string=True); e=R('eip')
            out.write('at %x eax=%08x ebx=%08x ecx=%08x edi=%08x esp=%08x [%s]\n'%(e,R('eax'),R('ebx'),R('ecx'),R('edi'),R('esp'),' '.join('%x'%(u32(R('esp')+4*i) or 0) for i in range(8)))); out.flush()
            if e==0x79017ef7: break
        break
gdb.execute("delete"); gdb.execute("detach"); out.close()
