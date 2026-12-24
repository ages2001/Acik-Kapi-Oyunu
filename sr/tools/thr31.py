#!/usr/bin/env python3
"""thr31.py VMDIR MEGABYTES [PID] - NT 3.1: every thread of a process (or the list of processes) with its user stack,
from a dump of the guest's memory taken while it runs (QEMU's pmemsave; nothing is stopped or changed)."""
import sys, struct, socket, json, os, mmap
vm, mb = sys.argv[1], int(sys.argv[2]); pid = int(sys.argv[3], 0) if len(sys.argv) > 3 else None
D = '/dev/shm/thr31.%d' % os.getpid()
s = socket.socket(socket.AF_UNIX); s.connect(vm + '/q.sock'); f = s.makefile('rw'); f.readline()
def q(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
q('qmp_capabilities'); q('human-monitor-command', **{'command-line': 'stop'}); r = q('pmemsave', val=0, size=mb << 20, filename=D); q('human-monitor-command', **{'command-line': 'cont'})
fd = open(D, 'rb'); M = mmap.mmap(fd.fileno(), 0, access=mmap.ACCESS_READ); os.unlink(D)
def p32(a): return struct.unpack_from('<I', M, a)[0] if 0 <= a <= len(M) - 4 else 0
def pa(v, cr3):
    e = p32((cr3 & ~0xfff) + (v >> 22) * 4)
    if not e & 1: return None
    if e & 0x80: return (e & 0xffc00000) + (v & 0x3fffff)
    t = p32((e & ~0xfff) + (v >> 12 & 1023) * 4)
    return (t & ~0xfff) + (v & 0xfff) if t & 1 else (t & ~0xfff) + (v & 0xfff) if (t & 0xc00) == 0x800 else None
def rd(v, n, cr3):
    o = b''
    while n > 0:
        k = min(n, 0x1000 - (v & 0xfff)); p = pa(v, cr3)
        if p is None or p + k > len(M): return o
        o += M[p:p + k]; v += k; n -= k
    return o
def u32(v, cr3): b = rd(v, 4, cr3); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
K = 0x39000
T = {}; pat = struct.pack('<I', 0x01d80005); i = M.find(pat)
while i >= 0:
    if i % 4 == 0 and i + 880 < len(M):
        d = struct.unpack_from('<220I', M, i)
        if d[1] in (0, 1):
            for k in range(2, 118):
                if d[k] >= 0x80000000 and d[k] == d[k + 1] and pa(d[k] - 4 * k, K) == i: T[d[k] - 4 * k] = d; break
    i = M.find(pat, i + 4)
P = {}
for va, d in T.items(): P.setdefault(d[130], []).append((d[131], va, d))
def proc(d):                                       # the process a thread belongs to (KTHREAD + 74h) and its page directory (+ 38h)
    v = d[0x74 // 4]; c = u32(v + 0x38, K); return (v, c) if c and c & 0xfff == 0 and c < len(M) else (v, None)
def mods(c):
    r = []; ld = u32(0x7ffef00c, c); h = ld + 0xc; e = u32(h, c); n = 0
    while e and e != h and n < 300:
        b = rd(e, 0x38, c)
        if len(b) < 0x38: break
        w = struct.unpack('<14I', b); L = w[11] & 0xffff; nm = rd(w[12], min(L, 120), c).decode('utf-16le', 'replace'); z = u32(w[6] + u32(w[6] + 0x3c, c) + 0x50, c) or 0x100000; r.append((w[6], z, nm)); e = w[0]; n += 1
    return r
X = {}
def exps(base, c):
    if base in X: return X[base]
    r = []; pe = base + u32(base + 0x3c, c); er, es = u32(pe + 0x78, c), u32(pe + 0x7c, c)
    if er:
        h = rd(base + er, 40, c)
        if len(h) == 40:
            nf, nn, af, an, ao = struct.unpack_from('<5I', h, 0x14)
            F = rd(base + af, 4 * nf, c); N = rd(base + an, 4 * nn, c); O = rd(base + ao, 2 * nn, c)
            for i in range(min(nn, len(N) // 4, len(O) // 2)):
                o = struct.unpack_from('<H', O, 2 * i)[0]
                if 4 * o + 4 <= len(F): r.append((struct.unpack_from('<I', F, 4 * o)[0], rd(base + struct.unpack_from('<I', N, 4 * i)[0], 48, c).split(b'\0')[0].decode('latin1')))
    r.sort(); X[base] = r; return r
def sym(v, ml, c):
    for b, z, n in ml:
        if b <= v < b + z:
            import bisect
            e = exps(b, c); i = bisect.bisect_right(e, (v - b, '~')) - 1
            return '%s+%x' % (n, v - b) + ('(%s+%x)' % (e[i][1], v - b - e[i][0]) if i >= 0 and v - b - e[i][0] < 0x1000 else '')
    return None
def iscall(v, c):
    b = rd(v - 7, 7, c)
    return len(b) == 7 and (b[2] == 0xe8 or b[1] == 0xff and b[2] & 0x38 == 0x10 or b[5] == 0xff and b[6] & 0x38 == 0x10 or b[4] == 0xff and b[5] & 0x38 == 0x10 or b[0] == 0xff and b[1] & 0x38 == 0x10 or b[3] == 0xff and b[4] & 0x38 == 0x10)
if pid is None:
    for p, l in sorted(P.items()):
        v, c = proc(l[0][2]); nm = ''
        if c: m = mods(c); nm = m[0][2] if m else '?'
        print('pid %3d %3d threads cr3 %s %s' % (p, len(l), '%06x' % c if c else '-', nm))
else:
    v, c = proc(P[pid][0][2]); ml = mods(c); print('pid %d cr3 %x, %d modules' % (pid, c, len(ml)))
    for tid, va, d in sorted(P[pid]):
        top, sp = d[0x178 // 4], d[0x17c // 4]; tf = None
        b = rd(sp, max(0, min(top - sp, 0x4000)), K)
        for o in range(0, len(b) - 20, 4):             # user EIP, CS 1B, EFLAGS, ESP, SS 23
            eip, cs, fl, esp, ss = struct.unpack_from('<5I', b, o)
            if cs & 0xffff == 0x1b and ss & 0xffff == 0x23 and esp < 0x80000000: tf = (eip, esp); 
        print('-- tid %d (%x) state %02x reason %02x %s' % (tid, tid, d[0x1cc // 4] & 255, d[0x1c8 // 4] >> 24, 'no user frame' if not tf else ''))
        if tf:
            eip, esp = tf; r = [sym(eip, ml, c) or '%08x' % eip]; st = rd(esp, 0x3000, c)
            for i in range(0, len(st) - 3, 4):
                w = struct.unpack_from('<I', st, i)[0]
                if w > 0x10000 and w < 0x80000000:
                    n = sym(w, ml, c)
                    if n and iscall(w, c): r.append(n)
                if len(r) > 45: break
            print('   ' + '\n   '.join(r))
