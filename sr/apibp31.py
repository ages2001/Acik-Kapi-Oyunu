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
out = open('/home/claude/vm/C/apibp31.out', 'w')
def s_a(p):
    b = rd(p, 200) if p else None
    return b.split(b'\0')[0].decode('latin1') if b else None
def s_w(p):
    b = rd(p, 400) if p else None
    if not b: return None
    t = b.decode('utf-16le', 'replace'); return t.split('\0')[0]
n = 0
while n < 300:
    try: gdb.execute("continue", to_string=True)
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if eip not in BPS: continue
    name, kind = BPS[eip]; n += 1
    a1 = u32(esp + 4) or 0
    det = s_a(a1) if kind == 'A' else s_w(a1) if kind == 'W' else ''
    out.write("%s ret=%08x a1=%08x %r a2=%08x a3=%08x\n" % (name, u32(esp) or 0, a1, det, u32(esp + 8) or 0, u32(esp + 12) or 0)); out.flush()
out.close()
