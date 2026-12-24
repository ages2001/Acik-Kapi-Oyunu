# bpdump31.py: BP=addr; at the hit dump registers and memory at the addresses in DUMPS
# ("reg+off:len" or "0xaddr:len", ';'-separated); once
import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
out = open('/home/claude/vm/C/bpdump31.out', 'w')
gdb.execute("hbreak *0x%x" % int(os.environ['BP'], 16))
hits = int(os.environ.get('HITS', '1'))
for h in range(hits):
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    regs = {r: int(gdb.parse_and_eval("$" + r)) & 0xffffffff for r in ('eip','eax','ebx','ecx','edx','esi','edi','ebp','esp')}
    out.write("HIT %s\n" % ' '.join('%s=%08x' % kv for kv in regs.items()))
    for d in os.environ.get('DUMPS', '').split(';'):
        if not d: continue
        a, n = d.split(':'); n = int(n, 16)
        if '+' in a: r, o = a.split('+'); addr = regs[r] + int(o, 16)
        elif a in regs: addr = regs[a]
        else: addr = int(a, 16)
        if a.startswith('*'): addr = u32(int(a[1:], 16))
        b = rd(addr, n) or b''
        out.write(" %s @%08x: %s\n" % (d, addr, ' '.join('%08x' % struct.unpack('<I', b[i:i+4])[0] for i in range(0, len(b) - 3, 4))))
    out.flush()
out.close()
gdb.execute("detach")
