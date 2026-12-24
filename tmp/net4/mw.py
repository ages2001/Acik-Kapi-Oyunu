import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock"%os.environ['VMD'])
inf=gdb.selected_inferior(); out=open('/tmp/net4/mw.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
CALL=int(os.environ['CALL'],16)
b=gdb.Breakpoint('*0x%x'%CALL,type=gdb.BP_HARDWARE_BREAKPOINT); out.write('set\n'); out.flush(); w=None; n=0; e=gdb.Breakpoint('*0x%x'%(CALL+5),type=gdb.BP_HARDWARE_BREAKPOINT)
while n<int(os.environ.get('MAXN','60')):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    n+=1; ip=R('eip'); sp=R('esp')
    if ip==CALL:
        a=[u32(sp+4*i) for i in range(6)]; s=a[3]; out.write('LB sends: %s struct data %s\n'%(' '.join('%x'%(x or 0) for x in a),hex(u32(s+0x14) or 0)))
        if w: w.delete()
        w=gdb.Breakpoint('*(unsigned int*)0x%x'%(s+0x14),gdb.BP_WATCHPOINT,gdb.WP_WRITE)
    elif ip==CALL+5:
        out.write('  back, result %x data %s\n'%(R('eax'),hex(u32(s+0x14) or 0)))
        if w: w.delete(); w=None
    else:
        out.write('  written: at %x now %s  esp %x: %s\n'%(ip,hex(u32(s+0x14) or 0),sp,' '.join('%x'%x for x in [u32(sp+4*i) or 0 for i in range(140)] if 0x766f1000<=x<0x76800000)))
    out.flush()
out.close()
