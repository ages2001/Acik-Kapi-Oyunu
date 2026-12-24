# apiret31.py: like apibp31.py, and the return value (eax) and the last error of each call
import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
BPS = {}
for item in os.environ.get('APIS', '').split(','):
    if not item: continue
    n, a, kind = item.split(':')
    BPS[int(a, 16)] = (n, kind)
    gdb.execute("hbreak *0x%x" % int(a, 16))
out = open('/home/claude/vm/C/apiret31.out', 'w')
def s_a(p):
    b = rd(p, 200) if p else None
    return b.split(b'\0')[0].decode('latin1') if b else None
def s_w(p):
    b = rd(p, 400) if p else None
    if not b: return None
    t = b.decode('utf-16le', 'replace'); return t.split('\0')[0]
n = 0
pending = None
while n < int(os.environ.get("NMAX", "200")):
    try: gdb.execute("continue", to_string=True)
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if pending and eip == pending[0]:
        eax = int(gdb.parse_and_eval("$eax")) & 0xffffffff
        teb = u32(0x7ffde018) if False else None
        out.write("   -> %s eax=%08x args=%s\n" % (pending[1], eax, ' '.join('%08x' % (u32(a) or 0) for a in pending[2])))
        if pending[1] == 'DeviceIoControl':
            ob, on, ret = pending[4]
            got = u32(ret) if ret else None
            b = rd(ob, min(on, 32)) if ob else None
            out.write("      out(%d)=%s got=%s\n" % (on, b.hex() if b else None, got))
        out.flush()
        gdb.execute("delete %d" % pending[3]); pending = None
        continue
    if eip not in BPS: continue
    name, kind = BPS[eip]; n += 1
    a1 = u32(esp + 4) or 0; ret = u32(esp) or 0
    det = s_a(a1) if kind == 'A' else s_w(a1) if kind == 'W' else ''
    det2 = s_a(u32(esp + 8) or 0) if kind == 'A2' else ''
    if name == 'DeviceIoControl' and ('%08x' % (u32(esp + 8) or 0)) in os.environ.get('SKIPCODES', '').split(','): n -= 1; continue
    flt = os.environ.get('FILTER')
    if flt and not any(f.lower() in ((det or '') + (det2 or '')).lower() for f in flt.split('|')): n -= 1; continue
    out.write("%s ret=%08x a1=%08x %r %r a2=%08x a3=%08x a4=%08x\n" % (name, ret, a1, det, det2, u32(esp + 8) or 0, u32(esp + 12) or 0, u32(esp + 16) or 0)); out.flush()
    if not pending:
        r = gdb.execute("hbreak *0x%x" % ret, to_string=True)
        num = int(r.split()[3]) if r.split()[0] == 'Hardware' else int(r.split()[1])
        extra = (u32(esp + 20) or 0, u32(esp + 24) or 0, u32(esp + 28) or 0) if name == 'DeviceIoControl' else None
        if name == 'DeviceIoControl':
            ib = u32(esp + 12) or 0; inn = u32(esp + 16) or 0
            bi = rd(ib, min(inn, 32)) if ib else None
            out.write("      code=%08x in(%d)=%s\n" % (u32(esp + 8) or 0, inn, bi.hex() if bi else None))
        pending = (ret, name, [esp + 8, esp + 12], num, extra)
out.close()
