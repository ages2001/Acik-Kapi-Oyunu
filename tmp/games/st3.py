import gdb, struct, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/games/gdb.sock")
o=open('/tmp/games/st3.out','w')
def w(s): o.write(s+'\n'); o.flush()
inf=gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return -1
gdb.execute("hbreak *0x80116a16"); gdb.execute("continue"); w('first ExAllocatePool')
gdb.execute("delete")
gdb.execute("watch *(int*)0x801981d0")
t0=time.time()
for n in range(400):
    try: gdb.execute("continue", to_string=True)
    except Exception as e: w('exc '+str(e)); break
    v=u32(0x801981d0); eip=int(gdb.parse_and_eval('$eip'))&0xffffffff
    w('%d eip=%08x val=%08x'%(n,eip,v&0xffffffff))
    if v<0x10000:
        w(gdb.execute("info registers eax ebx ecx edx esi edi ebp esp eip",to_string=True))
        w(gdb.execute("x/14i $eip-24",to_string=True)); w(gdb.execute("x/40xw $esp",to_string=True)); w(gdb.execute("x/24xw 0x80198180",to_string=True))
        break
    if time.time()-t0>90: break
gdb.execute("delete"); gdb.execute("detach")
