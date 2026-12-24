import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
BP = int(os.environ.get('BPADDR', '0x771b6b40'), 16)
VAL = int(os.environ.get('BPVAL', '0x2f5cb8'), 16)
gdb.execute("hbreak *0x%x" % BP)
out = open('/home/claude/vm/C/bpfree31.out', 'w')
n = 0; found = 0
while found < 3:
    try: gdb.execute("continue", to_string=True)
    except Exception as e: out.write("stop %s\n" % e); break
    n += 1
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    args = [u32(esp + 4 * k) or 0 for k in range(5)]
    if VAL in args[1:]:
        found += 1
        out.write("HIT %d args %s\n" % (n, ' '.join('%08x' % a for a in args)))
        out.write("  stack %s\n" % ' '.join('%08x' % (u32(esp + 4 * k) or 0) for k in range(64)))
        out.flush()
    if n % 5000 == 0: out.write("count %d\n" % n); out.flush()
out.close()
