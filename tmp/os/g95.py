"""g95.py : gdb script; env GS=socket, BP="name=addr:kind,..." kinds: create (name arg3), text (arg2), msg:M (arg2==M), out file OUTF, SECS"""
import gdb, os, struct, time
gdb.execute('set pagination off'); gdb.execute('set confirm off'); gdb.execute('set architecture i386')
gdb.execute('target remote ' + os.environ['GS'])
out = open(os.environ.get('OUTF', '/tmp/os/g95.out'), 'w')
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return b''
def u32(a): b = rd(a, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
def ws(a):
    if a < 0x10000: return '#%x' % a
    b = rd(a, 160) or rd(a, 40)
    return b.decode('utf-16le', 'replace').split('\0')[0][:60]
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
lim = int(os.environ.get('MAXN', '4000')); cnt = [0]
class B(gdb.Breakpoint):
    def __init__(s, name, addr, kind, hw):
        super().__init__('*0x%x' % addr, gdb.BP_HARDWARE_BREAKPOINT if hw else gdb.BP_BREAKPOINT, internal=True); s.n = name; s.k = kind
    def stop(s):
        try:
            sp = reg('esp'); a = [u32(sp + 4 * i) for i in range(14)]; k = s.k
            if k == 'create': t = 'ex=%x class=%s name=%s style=%x owner=%x' % (a[1], ws(a[2]), ws(a[3]), a[4], a[9])
            elif k == 'text': t = 'h=%x %s' % (a[1], ws(a[2]))
            elif k.startswith('m'):
                if a[2] not in [int(x, 16) for x in k[1:].split('/')]: return False
                t = 'h=%x m=%x wp=%x lp=%x' % (a[1], a[2], a[3], a[4])
                if a[2] in (0x81, 1): t += ' cs: name=%s class=%s' % (ws(u32(a[4] + 36)), ws(u32(a[4] + 40)))
                if a[2] == 0xC: t += ' ' + ws(a[4])
            else: t = ' '.join('%x' % x for x in a[1:6])
            out.write('%s ret=%x %s\n' % (s.n, a[0], t)); out.flush(); cnt[0] += 1
            if cnt[0] >= lim: s.enabled = False
        except Exception as e: out.write('ERR %s\n' % e)
        return False
hw = os.environ.get('HW', '1') == '1'
for b in os.environ['BP'].split(','):
    n, r = b.split('='); a, k = (r.split(':') + ['x'])[:2]; B(n, int(a, 16), k, hw)
def end():
    gdb.post_event(lambda: None)
import threading
t0 = time.time(); S = float(os.environ.get('SECS', '120'))
def killer():
    time.sleep(S); gdb.post_event(lambda: gdb.execute('interrupt'))
threading.Thread(target=killer, daemon=True).start()
gdb.execute('continue')
gdb.execute('delete'); 
try: gdb.execute('detach')
except Exception: pass
out.write('end\n'); out.close()
