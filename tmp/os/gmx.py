import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gmx.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
n = [0]
class B(gdb.Breakpoint):
    def stop(s):
        sp = reg('esp'); h = u32(sp + 4)
        if rd(0x543a4c, 7) != b'WARNING': return False
        lock = u32(0x5bc0a4)
        if s.k != 'mk' and (not lock or h != lock): return False
        out.write('%.1f %s h=%x arg2=%x ret=%x esp=%x next=%x %x %x\n' % (time.time() - t0, s.k, h, u32(sp + 8), u32(sp), sp, u32(sp + 12), u32(sp + 16), u32(sp + 20))); out.flush(); n[0] += 1
        return n[0] > 400
for x in os.environ['AD'].split(','): k, a = x.split('='); b = B('*0x%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.k = k
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
