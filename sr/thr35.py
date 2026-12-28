#!/usr/bin/env python3
"""thr35.py VMNAME [PROCESS [FRAMES]] - where the threads of a process wait (NT 3.51 guest, x86, running or stopped)
Reads the guest's memory once (QEMU pmemsave, into /dev/shm), finds the page
directories, the process by a part of its program's name, its TEBs, and each
thread's user registers in the trap frame on its kernel stack; then follows EBP.
Without PROCESS: the list of processes.  STK=1: also every code address on the stack."""
import sys, os, struct, mmap, json, socket, bisect
VM = '/home/claude/vm/' + sys.argv[1]; want = (sys.argv[2] if len(sys.argv) > 2 else '').upper(); NF = int(sys.argv[3]) if len(sys.argv) > 3 else 28
F = '/dev/shm/thr35.%d' % os.getpid()
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); f = s.makefile('rw'); f.readline()
def q(c, **a):
    f.write(json.dumps({'execute': c, 'arguments': a} if a else {'execute': c}) + '\n'); f.flush()
    while 1:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
q('qmp_capabilities'); n = q('query-memory-size-summary')['return']['base-memory']; q('pmemsave', val=0, size=n, filename=F); s.close()
M = mmap.mmap(os.open(F, os.O_RDONLY), n, prot=mmap.PROT_READ); os.unlink(F)
u = lambda a: struct.unpack_from('<I', M, a)[0]
class P:
    def __init__(p, cr3): p.c = cr3
    def ph(p, v):
        d = u(p.c + (v >> 22) * 4)
        if not d & 1: return None
        t = (d & ~0xFFF) + ((v >> 12) & 1023) * 4
        if t + 4 > n: return None
        e = u(t)
        if not e & 1:
            if e & 0x800 and not e & 0x400: pass                       # in transition: still in memory
            else: return None
        a = (e & ~0xFFF) | (v & 0xFFF)
        return a if a < n else None
    def r(p, v, k):
        o = b''
        while k:
            m = min(k, 0x1000 - (v & 0xFFF)); a = p.ph(v)
            if a is None: return o
            o += M[a:a + m]; v += m; k -= m
        return o
    def d(p, v):
        b = p.r(v, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else None
    def w(p, us):
        b = p.r(us, 8)
        if len(b) < 8: return ''
        l, m, a = struct.unpack('<HHI', b); return p.r(a, l).decode('utf-16-le', 'replace')
    def mods(p):
        L = []; ldr = p.d(0x7FFDF00C)
        if not ldr: return L
        h = ldr + 0x0C; e = p.d(h)
        for _ in range(300):
            if not e or e == h: break
            b, sz, nm = p.d(e + 0x18), p.d(e + 0x20), p.w(e + 0x24)
            if b: sz = p.d(b + (p.d(b + 0x3C) or 0) + 0x50); L.append((b, sz or 0, nm.split('\\')[-1].upper()))
            e = p.d(e)
        return sorted(L)
PR = []; print("memory", hex(n), hex(u(0x39c00)), file=sys.stderr) if os.environ.get("DBG") else None
for a in range(0, n, 4096):
    if u(a + 0xC00) & ~0xFFF == a and u(a + 0xC00) & 1:
        p = P(a); m = p.mods(); par = p.d(0x7FFDF010); exe = p.w(par + 0x38).split('\\')[-1] if par else ''
        if m: PR.append((p, exe or m[0][2], m))
if not want:
    for p, e, m in PR: print('cr3 %08x %s (%d modules)' % (p.c, e, len(m)))
    sys.exit()
EX = {}
MAPS = {'OLE32.DLL': ('ole32', 0x62240000), 'RXRPCRT4.DLL': ('rpcrt4', None)}                  # GNU ld maps of our Wine DLLs (function sections)
def gmap(nm):
    import re
    if nm not in MAPS: return None
    d = '/home/claude/RetroExtender/build/winesrc/build/%s.obj/%s.map' % (MAPS[nm][0], MAPS[nm][0]); L = []; base = None; cur = None
    if not os.path.exists(d): return None
    for l in open(d, errors='replace'):
        m2 = re.match(r'\s+0x([0-9a-f]+)\s+__image_base__', l)
        if m2: base = int(m2.group(1), 16)
        m2 = re.match(r'\s\.text\$(\S+)(.*)', l)
        if m2: cur = m2.group(1); l = m2.group(2)
        if cur:
            m2 = re.match(r'\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)', l)
            if m2:
                if int(m2.group(1), 16) and int(m2.group(2), 16): L.append((int(m2.group(1), 16), cur))
                cur = None
    return sorted((a - base, x) for a, x in L if base and a > base)
GM = {}
def names(p, b):
    if b in EX: return EX[b]
    L = []
    try:
        pe = b + p.d(b + 0x3C); ed = b + p.d(pe + 0x78); k = p.d(ed + 24); fn, na, no = (b + p.d(ed + i) for i in (28, 32, 36))
        for i in range(min(k, 6000)):
            z = p.r(b + p.d(na + 4 * i), 60).split(b'\0')[0].decode('latin-1'); o = struct.unpack('<H', p.r(no + 2 * i, 2))[0]; L.append((p.d(fn + 4 * o), z))
    except Exception: pass
    L = sorted(x for x in L if x[0]); EX[b] = L; return L
def sym(p, m, v):
    i = bisect.bisect_right([x[0] for x in m], v) - 1
    if i < 0 or v >= m[i][0] + m[i][1]: return '%08x' % v
    b, _, nm = m[i]
    if nm not in GM: GM[nm] = gmap(nm)
    L = GM[nm] or names(p, b); j = bisect.bisect_right([x[0] or 0 for x in L], v - b) - 1
    return '%s+%x%s' % (nm, v - b, ' (%s+%x)' % (L[j][1], v - b - L[j][0]) if j >= 0 and v - b - L[j][0] < 0x1000 else '')
for p, e, m in PR:
    if want not in e.upper(): continue
    print('== %s cr3 %08x' % (e, p.c)); T = []
    if os.environ.get('PMEM'):                                              # PMEM=addr:dwords,... with * for "through the pointer there"
        for z in os.environ['PMEM'].split(','):
            a, k = z.split(':'); st = a.count('*'); a = int(a.strip('*'), 16)
            for _ in range(st): a = p.d(a) or 0
            for i in range(0, int(k), 8): print('   %08x:' % (a + 4 * i), ' '.join('%08x' % (p.d(a + 4 * (i + j)) or 0) for j in range(8)))
        continue
    v = 0x7FFDE000
    while v > 0x7FD00000:
        b = p.r(v, 0x40)
        if len(b) >= 0x28:
            sb, sl = struct.unpack_from('<II', b, 4); tid = struct.unpack_from('<I', b, 0x24)[0]
            if struct.unpack_from('<I', b, 0x18)[0] == v: T.append((v, tid, sb, sl))
        v -= 0x1000
    # trap frames: EIP, CS = 1B, EFLAGS, ESP, SS = 23
    pat = struct.pack('<I', 0x1B); hits = {}; i = M.find(pat)
    while i >= 0:
        if i % 4 == 0 and i >= 0x6C and i + 16 <= n and u(i + 12) == 0x23:
            esp = u(i + 8); eip = u(i - 4)
            for t in T:
                if t[3] <= esp < t[2] and eip > 0x10000: hits.setdefault(t[0], []).append((i, eip, esp, u(i - 8 - 4)))
        i = M.find(pat, i + 4)
    for t in sorted(T, key=lambda t: t[1]):
        print('-- thread %x teb %x stack %x-%x' % (t[1], t[0], t[3], t[2])); best = None
        for i, eip, esp, _ in hits.get(t[0], []):
            ebp = u(i - 12); ra = p.d(esp)                               # KTRAP_FRAME: ... Ebp, ErrCode, Eip, SegCs, EFlags, Esp, SegSs
            if not ra or not any(b <= ra < b + z for b, z, _ in m): continue
            y = p.r(ra - 7, 7); ok = 0 if y[2:3] == b'\xe8' or b'\xff' in y[:6] else -20
            if y[1:3] == b'\xff\x15': g = p.d(struct.unpack('<I', y[3:7])[0]) or 0; ok += 40 if g <= eip < g + 0x20 else -10
            if sym(p, m, eip).startswith('NTDLL') and sym(p, m, ra).split('.')[0] in ('KERNEL32', 'NTDLL', 'CSRRTL', 'BASESRV'): ok += 15
            ok += sum(1 for k in range(12) if any(b <= (p.d(esp + 4 * k) or 0) < b + z for b, z, _ in m))
            if os.environ.get('ALL'): print('   ? eip %s esp %x ra %s ebp %x frame at %x points %d' % (sym(p, m, eip), esp, sym(p, m, ra), ebp, i, ok))
            if best is None or ok > best[0]: best = (ok, eip, esp, ebp)
        if not best: print('   (no trap frame found)'); continue
        _, eip, esp, ebp = best; print('   eip %s  esp %x  args %s' % (sym(p, m, eip), esp, ' '.join('%x' % (p.d(esp + 4 * k) or 0) for k in range(1, 6))))
        ra = p.d(esp)
        if ra: print('   ' + sym(p, m, ra))
        c = 0
        while c < NF and t[3] <= ebp < t[2]:
            x, y = p.d(ebp), p.d(ebp + 4)
            if not y: break
            print('   ' + sym(p, m, y)); c += 1
            if not x or x <= ebp: break
            ebp = x
        if os.environ.get('STK'):
            for a in range(esp, min(t[2], esp + 0x2800), 4):
                z = p.d(a)
                if z and any(b + 0x1000 <= z < b + s2 for b, s2, _ in m) and (p.r(max(z - 5, 0), 1) == b'\xe8' or p.r(z - 6, 1) == b'\xff' or p.r(z - 2, 1) == b'\xff' or p.r(z - 3, 1) == b'\xff'): print('      %x: %s' % (a, sym(p, m, z)))
