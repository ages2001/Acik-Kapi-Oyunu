import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gtr.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
class B(gdb.Breakpoint):
    def stop(s):
        d = u32(reg('esp') + 4); n = u32(d + 40); p = u32(d + 44)
        out.write('eax=%x ' % reg('eax')); out.write('%.2f %s ret=%x data=%x dwError=%x flags=%x steps %s\n' % (time.time() - t0, s.n, u32(reg('esp')), d, u32(d + 24), u32(d+32), ' '.join('%x' % u32(p + 4 * i) for i in range(min(n, 40))))); out.flush(); return False
for x in os.environ['AD'].split():
    n, a = x.split(':'); b = B('*%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.n = n
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
