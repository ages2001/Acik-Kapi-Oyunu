import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gdoor.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
class B(gdb.Breakpoint):
    def stop(s):
        out.write('%.2f %x eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x esp=%x efl=%x top=%x %x %x\n' % (time.time() - t0, s.a, reg('eax'), reg('ebx'), reg('ecx'), reg('edx'), reg('esi'), reg('edi'), reg('esp'), reg('eflags'), u32(reg('esp')), u32(reg('esp') + 4), u32(reg('esp') + 8))); out.flush(); return False
for a in os.environ['AD'].split(','): b = B('*0x%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.a = int(a, 16)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
