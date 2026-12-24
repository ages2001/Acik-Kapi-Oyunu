import gdb, struct, collections
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
gdb.execute("delete")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/cwp2.out', 'w')
gdb.execute("hbreak *0x460eef"); gdb.execute("hbreak *0x77fb03e4")
ring = collections.deque(maxlen=25)
while True:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if u32(0x460eef) is None: continue
    if eip == 0x460eef:
        a = [u32(esp + 4 * q) or 0 for q in range(5)]
        if a[2] != 0x84 and a[2] != 0x20: ring.append(a)
        continue
    rec = u32(esp)
    if rec and u32(rec) == 0xc0000005 and u32(rec + 12) == 0x77ea3a72:
        for a in ring: out.write("proc=%08x hwnd=%08x msg=%08x w=%08x l=%08x\n" % tuple(a))
        break
out.close()
gdb.execute("delete"); gdb.execute("detach")
