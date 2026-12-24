import gdb, struct, collections
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
gdb.execute("delete")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/pxs.out', 'w')
gdb.execute("hbreak *0x4a7e8d")
while True:
    gdb.execute("continue")
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if u32(esp + 8) == 0x30: break
gdb.execute("delete")
last = collections.deque(maxlen=300)
for i in range(400000):
    gdb.execute("stepi", to_string=True)
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    if eip >= 0x80000000: continue
    last.append((eip, int(gdb.parse_and_eval("$esp")) & 0xffffffff))
    if eip < 0x10000:
        break
out.write("steps %d\n" % i)
for e, s in last: out.write("%08x esp=%08x\n" % (e, s))
out.close()
gdb.execute("detach")
