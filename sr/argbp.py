import gdb, struct, os
# hardware breakpoints at APIS=name:addr:nargs,...; prints the stack arguments of each hit (up to MAXHITS)
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
BPS = {}
for item in os.environ.get('APIS', '').split(','):
    if not item: continue
    n, a, k = item.split(':'); BPS[int(a, 16)] = (n, int(k)); gdb.execute("hbreak *0x%x" % int(a, 16))
out = open('/home/claude/vm/C/argbp.out', 'w'); n = 0; mx = int(os.environ.get('MAXHITS', '60'))
while n < mx:
    try: gdb.execute("continue", to_string=True)
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff; esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if eip not in BPS: continue
    name, k = BPS[eip]; n += 1
    if k < 0:
        out.write("%s eax=%08x\n" % (name, int(gdb.parse_and_eval("$eax")) & 0xffffffff)); out.flush(); continue
    out.write("%s ret=%08x %s\n" % (name, u32(esp) or 0, " ".join("%08x" % (u32(esp + 4 + 4 * i) or 0) for i in range(k)))); out.flush()
out.close()
gdb.execute("detach")
