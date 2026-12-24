# pool31.py: NT 3.1 - stop where the pool inserts a free block into a list whose
# Blink is not a system address (the corruption seen as stop 0x0A at 80116c6f),
# and at KeBugCheckEx; dump the list heads and the blocks around
import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
out = open('/home/claude/vm/C/pool31.out', 'w')
gdb.execute("hbreak *0x80116c6f if $edx < 0x80000000")
gdb.execute("hbreak *0x%x" % int(os.environ.get('KBC', '0'), 16)) if os.environ.get('KBC') else None
def dump(a, n, tag):
    b = rd(a, n)
    if not b: out.write("  %s %08x: unreadable\n" % (tag, a)); return
    for i in range(0, len(b), 32):
        w = struct.unpack('<8I', b[i:i+32].ljust(32, b'\0'))
        asc = ''.join(chr(c) if 32 <= c < 127 else '.' for c in b[i:i+32])
        out.write("  %s %08x: %s  %s\n" % (tag, a + i, ' '.join('%08x' % x for x in w), asc))
while True:
    try: gdb.execute("continue", to_string=True)
    except Exception as e: out.write("stop %s\n" % e); break
    regs = {r: int(gdb.parse_and_eval("$" + r)) & 0xffffffff for r in ('eip','eax','ebx','ecx','edx','esi','edi','ebp','esp')}
    out.write("HIT %s\n" % ' '.join('%s=%08x' % kv for kv in regs.items())); out.flush()
    dump(regs['ebp'] - 0x40, 0x100, 'listheads')
    dump(regs['ecx'] - 0x40, 0x100, 'block')
    # the free blocks the corrupted head's Flink chain reaches
    h = regs['ebp']; f = u32(h); n = 0
    while f and f != h and n < 8:
        out.write(" flink %08x\n" % f); dump(f - 0x28, 0x60, 'fb'); f = u32(f); n += 1
    dump(regs['esp'], 0x80, 'stack')
    out.flush()
    break
out.close()
gdb.execute("detach")
