import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
gdb.execute("delete")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/cwp.out', 'w')
gdb.execute("hbreak *0x460eef")
n = 0; seen = 0
while n < 8 and seen < 20000:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    a = [u32(esp + 4 * q) or 0 for q in range(5)]
    seen += 1
    if u32(0x460eef) is None: continue
    if a[1] == 0 or a[0] == 0 or (a[0] & 0xffff0000) == 0xffff0000 or seen % 500 == 0:
        n += 1
        out.write("seen=%d proc=%08x hwnd=%08x msg=%08x w=%08x l=%08x\n" % (seen, a[0], a[1], a[2], a[3], a[4])); out.flush()
out.write("total %d\n" % seen)
out.close()
gdb.execute("delete"); gdb.execute("detach")
