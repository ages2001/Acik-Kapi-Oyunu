# snap.py - where the running thread is right now, N times: GVM=vm folder N=3
import gdb, struct, os, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM = os.environ.get('GVM', '/home/claude/vm/nt/nt4'); N = int(os.environ.get('N', '3'))
gdb.execute("target remote %s/gdb.sock" % VM); inf = gdb.selected_inferior()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return 0
def rd(a, n):
    while n > 0:
        try: return bytes(inf.read_memory(a, n))
        except Exception: n //= 2
    return b''
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def peb(): return u32(reg('fs_base') + 0x30)
def pname():
    pp = u32(peb() + 0x10); ln = u32(pp + 0x38) & 0xffff; buf = u32(pp + 0x3c)
    if buf < 0x10000: buf += pp
    return rd(buf, min(ln, 200)).decode('utf-16le', 'replace')
def mods():
    r = []; head = u32(peb() + 0xc) + 0xc; e = u32(head); k = 0
    while e and e != head and k < 160:
        base = u32(e + 0x18); ln = u32(e + 0x2c) & 0xffff
        if base: r.append((base, u32(base + u32(base + 0x3c) + 0x50), rd(u32(e + 0x30), min(ln, 80)).decode('utf-16le', 'replace')))
        e = u32(e); k += 1
    return sorted(r)
def where(a, m):
    for b, s, n in m:
        if b <= a < b + s: return '%s+%x' % (n, a - b)
    return '%08x' % a
def chain(sp, m, n=900, mx=40):
    r = []; blk = rd(sp, n * 4)
    for i in range(0, len(blk) - 3, 4):
        v = struct.unpack_from('<I', blk, i)[0]
        if not any(b <= v < b + s for b, s, _ in m): continue
        pre = rd(v - 7, 7)
        if len(pre) == 7 and (pre[2] == 0xe8 or (pre[5] == 0xff and pre[6] & 0x38 == 0x10) or (pre[4] == 0xff and pre[5] & 0x38 == 0x10) or (pre[1] == 0xff and pre[2] & 0x38 == 0x10)):
            r.append(where(v, m))
            if len(r) >= mx: break
    return ' '.join(r)
t = 0
for k in range(40):
    cs = reg('cs') & 3
    if cs == 3:
        m = mods(); t += 1
        print('SNAP %s eip %s  esp %x' % (pname().split('\\')[-1], where(reg('eip'), m), reg('esp'))); print('  ' + chain(reg('esp'), m))
        if t >= N: break
    gdb.execute('continue &'); time.sleep(0.4); gdb.execute('interrupt'); time.sleep(0.5)
gdb.execute('detach')
