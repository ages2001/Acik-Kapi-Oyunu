import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock" % os.environ['VM']); inf=gdb.selected_inferior()
gdb.Breakpoint('*0x3c01e310',type=gdb.BP_HARDWARE_BREAKPOINT); gdb.execute("continue",to_string=True)
u=lambda a: struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
print('g_n',u(0x3c16fb0c),'g_hi',u(0x3c16fb10)); hi=u(0x3c16fb10); used=0; sz={}; tot=0
for i in range(hi):
    m=bytes(inf.read_memory(0x3c150a98+0x7c*i,0x7c)); f=struct.unpack('<31I',m)
    if f[0]: used+=1; sz[f[9]]=sz.get(f[9],0)+1; tot+=f[7]
print('used',used,'by bpp',sz,'bytes of pixels',tot)
gdb.execute("delete"); gdb.execute("detach")
