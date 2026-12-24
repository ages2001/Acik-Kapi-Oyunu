import gdb, os, struct, time, threading
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386'); gdb.execute('target remote ' + os.environ['GS'])
out = open('/tmp/os/gexc.out', 'w'); inf = gdb.selected_inferior(); n = [0]
def rd(a, k):
    try: return bytes(inf.read_memory(a, k))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def txt(a):
    b = rd(a, 60).split(b'\0')[0]
    return b.decode('latin1') if len(b) > 3 and all(32 <= c < 127 for c in b) else ''
def isupx(): b = rd(0x400000, 0x400); return b'UPX0' in b
class B(gdb.Breakpoint):
    def stop(s):
        if not isupx(): return False
        n[0] += 1
        if n[0] > 6: return False
        sp = reg('esp'); out.write('\nhit %d eip=%x esp=%x ebp=%x eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x\n' % (n[0], reg('eip'), sp, reg('ebp'), reg('eax'), reg('ebx'), reg('ecx'), reg('edx'), reg('esi'), reg('edi')))
        for i in range(400):
            v = u32(sp + 4 * i); t = ''
            if v == 0xC0000005 or v == 0xC000001D or v == 0xE06D7363: t = 'CODE ' + ' '.join('%x' % u32(sp + 4 * (i + k)) for k in range(1, 8))
            elif v > 0x401000:
                p = rd(v - 7, 7)
                if len(p) == 7 and (p[2] == 0xE8 or p[1:3] == b'\xff\x15' or p[5] == 0xFF and 0xD0 <= p[6] <= 0xD7 or p[4] == 0xFF and p[5] & 0xC0 == 0x40): t = 'ret?'
                x = txt(v); t += ' "%s"' % x if x else ''
            if t: out.write(' +%x: %08x %s\n' % (4 * i, v, t))
        out.flush(); return False
for a in os.environ['AD'].split(','): B('*0x%s' % a, gdb.BP_HARDWARE_BREAKPOINT, internal=True)
def killer(): time.sleep(float(os.environ.get('SECS', '60'))); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue'); gdb.execute('delete'); gdb.execute('detach')
