# gdb -q -batch -x dxcalls.py : every draw call of FR frames of the game (REXDX at BASE), to OUT
import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
B = int(os.environ.get('BASE', 'df0000'), 16) - 0x400000; FR = int(os.environ.get('FR', '3')); out = open(os.environ.get('OUT', '/tmp/games/m/calls.txt'), 'w')
gdb.execute("target remote /home/claude/vm/games/gdb.sock"); inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b'\0' * n
def u(a): return struct.unpack('<I', rd(a, 4))[0]
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
gdb.execute("hbreak *0x%x" % (0x41a100 + B)); gdb.execute("hbreak *0x%x" % (0x41d840 + B))
MW = float(os.environ.get('MW', '9999')); n = 0; fr = 0; AR = [float(v) for v in os.environ.get('AR', '296,340,340,372').split(',')]
while fr <= FR and n < 4000:
    gdb.execute("continue", to_string=True); e = reg('eip')
    if e == 0x41d840 + B: fr += 1; out.write('--- frame %d\n' % fr); continue
    if e != 0x41a100 + B: out.write('stop at %x\n' % e); break
    if not fr: continue
    d, p, c, st = reg('eax'), reg('edx'), reg('ebx'), reg('ecx'); sp = reg('esp'); basev, ind, up, stride = struct.unpack('<4I', rd(sp + 4, 16)); n += 1
    s = d + 96; rs = lambda i: u(s + 4 * i); ts = lambda g, i: u(s + 840 + 33 * 4 * g + 4 * i)
    tex = u(s + 20300); fvf = u(s + 20652)
    ibo = u(s + 20384 + 256)
    if up or not ind: continue
    b, off, stride, fq = struct.unpack('<4I', rd(s + 20384, 16)); vb = u(b + 24) + off; ip = u(ibo + 24) + st * 2
    ix = struct.unpack('<%dH' % (c * 3), rd(ip, c * 6)); qs = {}
    for k in range(0, c * 3, 6):
        t = [struct.unpack_from('<2f', rd(vb + (i + basev) * stride, 8)) for i in ix[k:k + 6]]; col = u(vb + (ix[k] + basev) * stride + 12)
        x0, y0, x1, y1 = min(q[0] for q in t), min(q[1] for q in t), max(q[0] for q in t), max(q[1] for q in t)
        if x1 - x0 < MW and x1 > AR[0] and x0 < AR[2] and y1 > AR[1] and y0 < AR[3]: out.write('   %dx%d tex %x at %.0f,%.0f-%.0f,%.0f col %08x blend %d %d->%d op %d stage %d,%d,%d alpha %d,%d,%d aref %d\n' % (u(tex + 2856) if tex else 0, u(tex + 2860) if tex else 0, tex, x0, y0, x1, y1, col, rs(27), rs(19), rs(20), rs(171), ts(0, 1), ts(0, 2), ts(0, 3), ts(0, 4), ts(0, 5), ts(0, 6), rs(24)))
out.close(); gdb.execute("delete"); gdb.execute("detach")
