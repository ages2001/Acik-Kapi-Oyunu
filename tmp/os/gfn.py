import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote 127.0.0.1:12399')
out = open('/tmp/os/gfn.out', 'w'); inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return 0xdead
class B(gdb.Breakpoint):
    def stop(s):
        out.write('stock no %d eax %x\n' % (u32(0x1022868), int(gdb.parse_and_eval('$eax'))&0xffffffff)); out.flush(); return False
B('*0x100c3e3', gdb.BP_HARDWARE_BREAKPOINT, internal=True)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
