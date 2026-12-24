import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gwat.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time(); on = [0]; N = [0]
W = int(os.environ['W'], 16)
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
class B(gdb.Breakpoint):
    def stop(s):
        on[0] = reg('esp') >> 16; out.write('%.2f Update, heap head %s\n' % (time.time() - t0, rd(0x410000, 0x90).hex())); out.flush(); return False
class C(gdb.Breakpoint):
    def stop(s): on[0] = 0; out.write('%.2f end\n' % (time.time() - t0)); out.flush(); return False
class Wp(gdb.Breakpoint):
    def stop(s):
        v = u32(W); N[0] += 1
        if (reg('esp') >> 16) in (0x63, 0x64) and (v & 0xffff) == 0xbad0 or v == 0x0a18bad1 or on[0] and N[0] < 4000:
            st = [u32(reg('esp') + 4 * i) for i in range(48)]
            out.write('%.2f eip=%x v=%x eax=%x ecx=%x edi=%x esi=%x st %s\n' % (time.time() - t0, reg('eip'), v, reg('eax'), reg('ecx'), reg('edi'), reg('esi'), ' '.join('%x' % x for x in st if x > 0x400000))); out.flush()
        return False
b = B('*0x5a0bcc40', gdb.BP_HARDWARE_BREAKPOINT, internal=True); Wp('*(int*)0x%x' % W, gdb.BP_WATCHPOINT, gdb.WP_WRITE, internal=True)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
