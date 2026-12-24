import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote 127.0.0.1:12399')
out = open('/tmp/os/gmp.out', 'w'); inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return 0
class B(gdb.Breakpoint):
    def stop(s):
        sp = int(gdb.parse_and_eval('$esp')) & 0xffffffff
        if int(gdb.parse_and_eval('$cs'))&3 != 3: return False
        out.write('ret %x hwnd %x btn %d idx %d state %x\n' % tuple(u32(sp+4*i) for i in range(5))); out.flush(); return False
B('*0x1003266', gdb.BP_HARDWARE_BREAKPOINT, internal=True)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
