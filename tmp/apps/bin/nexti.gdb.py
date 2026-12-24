# nexti.gdb.py - from the first hit of ADDR step over calls until the function returns; prints each call and its answer.  VM, ADDR, MAX
import gdb, os, struct, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock" % os.environ['VM']); inf=gdb.selected_inferior(); r=lambda n: int(gdb.parse_and_eval('$'+n))&0xffffffff
a=int(os.environ['ADDR'],16); b=gdb.Breakpoint('*0x%x'%a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); gdb.execute("continue", to_string=True); b.delete()
def rdm(pc,k):
    try: return bytes(inf.read_memory(pc,k))
    except gdb.MemoryError: pass
    gdb.execute("stepi", to_string=True); tb=gdb.Breakpoint('*0x%x'%pc, gdb.BP_HARDWARE_BREAKPOINT, internal=True)          # (the page comes with the fault)
    while 1:
        gdb.execute("continue", to_string=True)
        if r('eip')==pc and r('cr3')==cr: break
    tb.delete(); return bytes(inf.read_memory(pc,k))
cr=r('cr3'); sp=r('esp'); ret=struct.unpack('<I',bytes(inf.read_memory(sp,4)))[0]; cr=r('cr3'); print('args',[hex(x) for x in struct.unpack('<4I',bytes(inf.read_memory(sp+4,16)))]); t0=time.time(); n=0
while time.time()-t0<float(os.environ.get('MAX','120')):
    pc=r('eip')
    if pc==ret and r('esp')>sp: print('returned eax=%08x after %d'%(r('eax'),n)); break
    m=rdm(pc,7); L=0
    if m[0]==0xe8: L=5
    elif m[0]==0xff and (m[1]>>3)&7==2: L={0x15:6}.get(m[1], 3 if m[1]>>6==1 else 6 if m[1]>>6==2 else 2)
    if L:
        t=(pc+5+struct.unpack('<i',m[1:5])[0])&0xffffffff if m[0]==0xe8 else struct.unpack('<I',bytes(inf.read_memory(struct.unpack('<I',m[2:6])[0],4)))[0] if m[1]==0x15 else 0
        tb=gdb.Breakpoint('*0x%x'%(pc+L), gdb.BP_HARDWARE_BREAKPOINT, internal=True)
        while 1:
            gdb.execute("continue", to_string=True)
            if r('cr3')==cr and r('eip')==pc+L: break
            if time.time()-t0>200: break
        tb.delete(); print('%08x call %08x -> %08x'%(pc,t,r('eax')))
    else: gdb.execute("stepi", to_string=True)
    n+=1
gdb.execute("detach")
