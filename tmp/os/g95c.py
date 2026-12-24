"""g95c.py: which icon functions run, with results"""
import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/g95c.out', 'w'); inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
class B(gdb.Breakpoint):
    def stop(s):
        sp = reg('esp'); a = [u32(sp + 4 * i) for i in range(13)]; x = ''
        if s.k == 'argb': a[1:5] = [reg('eax'), reg('edx'), reg('ebx'), reg('ecx')]; px = rd(a[1], min(a[2] * a[3], 1024) * 4); al = px[3::4]; x = 'alpha: 0 %d, 255 %d, between %d' % (al.count(0), al.count(255), len(al) - al.count(0) - al.count(255))
        if s.k == 'res': x = rd(a[1], 24).hex(); open('/tmp/os/ico_%d.png' % a[2], 'wb').write(rd(a[1], a[2]))
        if s.k == 'ind': ii = struct.unpack('<5I', rd(a[1], 20)); x = 'icon %d hot %d %d mask %x colour %x' % ii
        out.write('%s ret=%x %s | %s\n' % (s.k, a[0], ' '.join('%x' % v for v in a[1:12]), x)); out.flush(); return False
for kv in os.environ['AD'].split(','):
    k, v = kv.split('='); b = B('*0x' + v, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.k = k
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete')
try: gdb.execute('detach')
except Exception: pass
out.write('end\n'); out.close()
