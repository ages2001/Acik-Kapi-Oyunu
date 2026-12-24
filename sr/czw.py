import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/czw.out', 'w')
for a in (0x658d8b, 0x658d90): gdb.execute("hbreak *0x%x" % a)
n = 0
while n < 6:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esi = int(gdb.parse_and_eval("$esi")) & 0xffffffff
    eax = int(gdb.parse_and_eval("$eax")) & 0xffffffff
    if u32(0x658d8b) is None: continue
    n += 1
    out.write("eip=%08x esi=%08x eax=%08x this.hwnd=%s words=%s\n" % (eip, esi, eax, hex(u32(esi + 0x20) or 0),
              ' '.join('%08x' % (u32(esi + 4 * q) or 0) for q in range(12))))
    out.flush()
out.close()
gdb.execute("delete"); gdb.execute("detach")
