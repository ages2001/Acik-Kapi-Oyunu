import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return None
out = open('/home/claude/vm/C/cdw.out', 'w')
ENTRY = int(__import__('os').environ['CDW'], 16)
gdb.execute("hbreak *0x%x" % ENTRY)
n = 0; ret = None
while n < 20:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if u32(0x658d8b) is None: continue          # not CPU-Z
    n += 1
    if eip == ENTRY:
        t = u32(esp + 8)
        out.write("CALL ret=%08x hinst=%08x tmpl=%08x parent=%08x proc=%08x lp=%08x tmplwords=%s\n" % (u32(esp) or 0, u32(esp+4) or 0, t or 0, u32(esp+12) or 0, u32(esp+16) or 0, u32(esp+20) or 0,
                  ' '.join('%08x' % (u32(t + 4*q) or 0) for q in range(8)) if t else ''))
        ret = u32(esp)
        gdb.execute("hbreak *0x%x" % ret)
    elif eip == ret:
        teb = None
        out.write("RETURN eax=%08x\n" % (int(gdb.parse_and_eval("$eax")) & 0xffffffff))
        gdb.execute("delete"); gdb.execute("hbreak *0x%x" % ENTRY); ret = None
    out.flush()
out.close()
gdb.execute("delete"); gdb.execute("detach")
