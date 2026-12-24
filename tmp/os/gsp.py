import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gsp.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
n = [0]
class B(gdb.Breakpoint):
    def stop(s):
        if rd(0x543a4c, 7) != b'WARNING': return False
        out.write('%.1f %x eax=%x ecx=%x edx=%x ebx=%x esi=%x edi=%x ebp=%x hLock=%x bActive.. %s init=%x\n' % (time.time() - t0, s.a, reg('eax'), reg('ecx'), reg('edx'), reg('ebx'), reg('esi'), reg('edi'), reg('ebp'), u32(0x5bc0a4), rd(0x5bc088, 48).hex(), u32(reg('ebp') - 0xabc))); out.flush(); n[0] += 1
        return n[0] > 40
for a in os.environ['AD'].split(','): b = B('*0x%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.a = int(a, 16)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
