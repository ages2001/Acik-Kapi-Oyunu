import gdb, struct, os, re
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; REPO=os.environ['REPO']; gdb.execute("target remote %s/gdb.sock" % VM); inf=gdb.selected_inferior()
os.environ['SYMS']=''
exec(open('/tmp/apps/sympart.py').read())
ML=mods()
M={n.upper():b for b,z,n in ML}
def wh(a):
    for b,s,n in ML:
        if b<=a<b+s: return '%s+%x'%(n,a-b)
    return '%08x'%a
gdb.Breakpoint('*0x%x'%(M['NTDLL.DLL']+0xce40),type=gdb.BP_HARDWARE_BREAKPOINT)
for k in range(int(os.environ.get('N','2'))):
    gdb.execute("continue",to_string=True); sp=reg('esp'); r=u32(sp); c=u32(sp+4)
    print('EXC code=%x flags=%x addr=%s n=%x p=%x %x'%(u32(r),u32(r+4),wh(u32(r+12)),u32(r+16),u32(r+20),u32(r+24)))
    g=lambda o:u32(c+o)
    print('CTX flags=%x eip=%s eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x ebp=%x esp=%x'%(g(0),wh(g(0xb8)),g(0xb0),g(0xa4),g(0xac),g(0xa8),g(0xa0),g(0x9c),g(0xb4),g(0xc4)))
    fs=reg('fs_base'); h=u32(fs)
    print('fs',hex(fs),'tid',hex(u32(fs+0x24)))
    e=h
    for q in range(20):
        if e in (0,0xffffffff): break
        print('  seh frame %x handler %s'%(e,wh(u32(e+4)))); e=u32(e)
    sp=g(0xc4); print('STACK',' '.join('%x:%s'%(sp+4*q,wh(u32(sp+4*q))) for q in range(0,1400) if wh(u32(sp+4*q)).find('+')>0)[:9000])
gdb.execute("delete"); gdb.execute("detach")
