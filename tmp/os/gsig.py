import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gsig.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
class B(gdb.Breakpoint):
    def stop(s):
        sp = reg('esp'); out.write('%.2f %s eax=%x ecx=%x edx=%x ret=%x args %x %x %x %x\n' % (time.time() - t0, s.n, reg('eax'), reg('ecx'), reg('edx'), u32(sp), u32(sp+4), u32(sp+8), u32(sp+12), u32(sp+16)))
        if s.n == 'Update': p = u32(sp + 8); out.write('   data %s\n' % rd(p, 96).hex())
        if s.n == 'Alloc':
            for q in (reg('eax'), u32(sp + 4)):
                i = u32(q); out.write('   md %x: %s\n   info %x: %s\n' % (q, rd(q, 16).hex(), i, rd(i, 80).hex()))
        out.flush(); return False
for n, a in (('Update', 0x5a0bcc40), ('Alloc', 0x5a0a2b40)): b = B('*0x%x' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.n = n
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
