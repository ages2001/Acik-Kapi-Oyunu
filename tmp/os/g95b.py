"""g95b.py: GetDIBits calls out of the common controls, with what comes back"""
import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/g95b.out', 'w'); inf = gdb.selected_inferior(); pend = {}
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def inb(b): 
    try: return b.decode('ascii')
    except Exception: return b.hex()
class R(gdb.Breakpoint):
    def stop(s):
        if s.what:
            bits, bi = s.what
            h = rd(bi, 40); out.write('   = %x  hdr %s table %s\n     bits %s | %s\n' % (reg('eax'), h.hex(), rd(bi + 40, 12).hex(), rd(bits, 64).hex(), rd(bits + 128, 16).hex())); out.flush(); s.what = None
        return False
class B(gdb.Breakpoint):
    def stop(s):
        try:
            sp = reg('esp'); a = [u32(sp + 4 * i) for i in range(9)]
            if not 0x7bdd0000 <= a[0] < 0x7bef0000: return False
            if s.k == 'dib':
                h = struct.unpack('<IiiHHII', rd(a[6], 24)); out.write('GetDIBits ret=%x dc=%x bm=%x start=%d n=%d bits=%x h=%s use=%d\n' % (a[0], a[1], a[2], a[3], a[4], a[5], h, a[7]))
                s.r.what = (a[5], a[6])
                if s.r.at != a[0]:
                    s.r.delete(); s.r = R('*0x%x' % a[0], gdb.BP_HARDWARE_BREAKPOINT, internal=True); s.r.at = a[0]; s.r.what = (a[5], a[6])
            else: out.write('%s ret=%x %x %x %x %x %x\n' % (s.k, a[0], a[1], a[2], a[3], a[4], a[5]))
            out.flush()
        except Exception as e: out.write('ERR %s\n' % e); out.flush()
        return False
def mk(addr, k): b = B('*0x%x' % addr, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.k = k; return b
A = dict(x.split('=') for x in os.environ['AD'].split(','))
b = mk(int(A['dib'], 16), 'dib'); b.r = R('*0x7bdd1000', gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.r.at = 0; b.r.what = None
for k in A:
    if k != 'dib': mk(int(A[k], 16), k)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete')
try: gdb.execute('detach')
except Exception: pass
out.write('end\n'); out.close()
