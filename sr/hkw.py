import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
gdb.execute("delete")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/hkw.out', 'w')
B = {0x77eb06d5: 'SetWindowsHookExW', 0x77ead66b: 'CallNextHookEx', 0x77ea4bee: 'Unhook', 0x77ebb314: 'CreateDialogIndirectParamW'}
for a in B: gdb.execute("hbreak *0x%x" % a)
n = 0
while n < 60:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if u32(0x658d8b) is None: continue
    n += 1
    out.write("%s ret=%08x args=%s\n" % (B.get(eip, hex(eip)), u32(esp) or 0, ' '.join('%08x' % (u32(esp + 4 * q) or 0) for q in range(1, 5))))
    out.flush()
out.close()
gdb.execute("delete"); gdb.execute("detach")
