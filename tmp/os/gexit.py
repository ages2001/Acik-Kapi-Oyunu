"""gexit.py: stop at ExitProcess / TerminateProcess of KERNEL32, write registers, the stack and what looks like return addresses"""
import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gexit.out', 'w'); inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def txt(a):
    b = rd(a, 48).split(b'\0')[0]
    return b.decode('latin1') if len(b) > 3 and all(32 <= c < 127 for c in b) else ''
n = [0]
class B(gdb.Breakpoint):
    def stop(s):
        try:
            sp = reg('esp'); out.write('\n%s eip=%x esp=%x ebp=%x code=%x cr3=%s\n' % (s.k, reg('eip'), sp, reg('ebp'), u32(sp + 4), ''))
            for i in range(700):
                v = u32(sp + 4 * i); t = ''
                if v > 0x401000:
                    p = rd(v - 7, 7)
                    if len(p) == 7 and (p[2] == 0xE8 or p[1:3] == b'\xff\x15' or p[5] == 0xFF and 0xD0 <= p[6] <= 0xD7 or p[4] == 0xFF and p[5] & 0xC0 == 0x40): t = 'ret?'
                    x = txt(v); t += ' "%s"' % x if x else ''
                if t: out.write(' +%x: %08x %s\n' % (4 * i, v, t))
            out.flush(); n[0] += 1
        except Exception as e: out.write('ERR %s\n' % e); out.flush()
        return n[0] > 6
for x in os.environ['AD'].split(','):
    k, a = x.split('='); b = B('*0x%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.k = k
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
