import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/greg.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def us(p):
    l = u32(p) & 0xffff; b = u32(p + 4); return rd(b, min(l, 300)).decode('utf-16le', 'replace')
def pname():
    pp = u32(u32(reg('fs_base') + 0x30) + 0x10); return us(pp + 0x38)[-20:]
class B(gdb.Breakpoint):
    def stop(s):
        sp = reg('esp'); a = [u32(sp + 4 * i) for i in range(0, 8)]
        d = ''
        if s.n == 'NtSetValueKey': d = 'h=%x value %r data %s' % (a[1], us(a[2]), rd(a[5], min(a[6], 40)).hex())
        elif s.n == 'NtDeleteValueKey': d = 'h=%x value %r' % (a[1], us(a[2]))
        elif s.n == 'NtCreateKey': o = a[3]; d = 'acc=%x root=%x name %r' % (a[2], u32(o + 4), us(u32(o + 8)))
        else: d = ' '.join('%x' % x for x in a[1:6])
        st = [u32(sp + 4 * i) for i in range(1, 160)]; st = ['%x' % x for x in st if 0x10000000 < x < 0x20000000 or 0x401000 <= x < 0x900000][:8]
        out.write('%.2f %s %s %s ret=%x st %s\n' % (time.time() - t0, pname(), s.n, d, a[0], ' '.join(st))); out.flush(); return False
for x in open('/tmp/os/ad4.txt').read().split():
    n, a = x.split(':'); b = B('*%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.n = n
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
