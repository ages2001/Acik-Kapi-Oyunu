import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/N/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/ijw.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
gdb.execute("hbreak *0x%x"%(0x3b670000+int(os.environ['CDM'],16)),to_string=True); out.write('set\n'); out.flush(); n=0
while n<40:
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    n+=1; sp=R('esp'); a=[u32(sp+4*i) for i in range(5)]; b=a[1]; sz=None
    if b and u32(b) and (u32(b)&0xffff)==0x5a4d: sz=u32(b+u32(b+0x3c)+0x50)
    out.write('cordllmain ret=%s inst=%s reason=%s size=%s\n'%tuple(hex(x) if x is not None else None for x in (a[0],b,a[2],sz))); out.flush()
    if sz==0x4d000 and a[2]==1:
        gdb.execute("delete"); L=[int(x,16) for x in os.environ['PTS'].split(',')]
        for i in range(0,1):
            for x in L[:4]: gdb.execute("hbreak *0x%x"%(b+x),to_string=True)
        for k in range(20):
            gdb.execute("continue",to_string=True); e=R('eip')
            out.write('at +%x eax=%08x ecx=%08x esp=%08x [%s]\n'%(e-b,R('eax'),R('ecx'),R('esp'),' '.join('%x'%(u32(R('esp')+4*i) or 0) for i in range(8)))); out.flush()
        break
gdb.execute("delete"); gdb.execute("detach"); out.close()
