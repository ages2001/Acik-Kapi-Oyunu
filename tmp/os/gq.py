import gdb, os, struct, time, threading, json, bisect
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gq.out', 'w'); inf = gdb.selected_inferior(); t0 = time.time()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
E = [tuple(x) for x in json.load(open('/tmp/os/nt4k.json'))]
def sym(a):
    i = bisect.bisect(E, (a, '~')) - 1; return '%s+%x' % (E[i][1], a - E[i][0]) if i >= 0 else '%x' % a
Q = [a for a, n in E if n == 'ExQueueWorkItem'][0]
class B(gdb.Breakpoint):
    def stop(s):
        sp = reg('esp'); w = u32(sp + 4); w2 = reg('ecx')
        if 0x8014a100 not in (w, w2): return False
        th = u32(0xffdff124); pr = u32(th + 0x44); nm = rd(pr + 0x1dc, 16)
        out.write('%.2f work item queued, process %r, eip %x\n' % (time.time() - t0, nm.split(b'\0')[0], reg('eip')))
        bp = reg('ebp'); 
        for i in range(24):
            r = u32(bp + 4); out.write('   %x %s   args %s\n' % (r, sym(r) if 0x80100000 <= r < 0x801c0000 else '', ' '.join('%x' % u32(bp + 8 + 4 * k) for k in range(5)))); n = u32(bp)
            if n <= bp: break
            bp = n
        out.write('   raw ' + ' '.join('%x' % x for x in (u32(sp + 4 * i) for i in range(200)) if 0x80100000 <= x < 0x801c0000 or 0xf0000000 <= x < 0xff000000 or 0x401000 <= x < 0x600000 or 0x77f00000 <= x < 0x78000000) + '\n')
        out.flush(); return False
B('*0x%x' % Q, gdb.BP_HARDWARE_BREAKPOINT, internal=True)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
