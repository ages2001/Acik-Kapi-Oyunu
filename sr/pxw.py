import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
gdb.execute("delete")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/pxw.out', 'w')
for a in (0x4a81fd, 0x4a7e8d, 0x4a81f7): gdb.execute("hbreak *0x%x" % a)
n = 0
while n < 12:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    eax = int(gdb.parse_and_eval("$eax")) & 0xffffffff
    if u32(0x58e0c4) is None: continue          # another process
    n += 1
    out.write("eip=%08x eax=%08x hwnd=%08x old=%08x args=%s\n" % (eip, eax, u32(0x58e0c4) or 0, u32(0x58e0c0) or 0,
              ' '.join('%08x' % (u32(esp + 4 * i) or 0) for i in range(6))))
    out.flush()
out.close()
gdb.execute("delete"); gdb.execute("detach")
