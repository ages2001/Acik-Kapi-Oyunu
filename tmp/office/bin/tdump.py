#!/usr/bin/env python3
"""tdump.py [NAMEPART] [-k] : every process of the NT 3.1 guest with its threads' user-mode call chains (module+offset), read from
a copy of the guest's RAM (pmemsave) - for programs that hang.  VM=/home/claude/vm/NAME.  by ages2001"""
import sys, os, struct, subprocess, re
VM = os.environ.get('VM', '/home/claude/vm/office'); QMP = ['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp']
MB = int(os.environ.get('MEM', '384')); ram = os.environ.get('RAMF', '/tmp/office/ram.bin'); want = [a for a in sys.argv[1:] if not a.startswith('-')]
if not os.environ.get('KEEP'): subprocess.run(QMP + ['pmemsave 0 0x%x "%s"' % (MB << 20, ram)], capture_output=True)
import mmap
f = open(ram, 'rb'); M = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ); N = len(M)
def p32(pa): return struct.unpack_from('<I', M, pa)[0] if pa + 4 <= N else 0
dirs = [p for p in range(0, N, 4096) if M[p + 0xC00] & 1 and p32(p + 0xC00) & 0xFFFFF000 == p]
class Proc:
    def __init__(s, d): s.d = d; s.tc = {}
    def v2p(s, va):
        pg = va >> 12
        if pg in s.tc: r = s.tc[pg]
        else:
            r = None; e = p32(s.d + (va >> 22) * 4)
            if e & 1 and (e & 0xFFFFF000) < N:
                if e & 0x80: r = (e & 0xFFC00000) + (va & 0x3FF000)
                else:
                    t = p32((e & 0xFFFFF000) + ((va >> 12) & 1023) * 4)
                    if t & 1: r = t & 0xFFFFF000
                    elif t & 0x800 and not t & 0x400: r = t & 0xFFFFF000      # transition page: still in memory
            if r is not None and r >= N: r = None
            s.tc[pg] = r
        return None if r is None else r + (va & 4095)
    def rd(s, va, n):
        o = b''
        while n > 0:
            p = s.v2p(va); k = min(n, 4096 - (va & 4095))
            if p is None: return o
            o += M[p:p + k]; va += k; n -= k
        return o
    def u32(s, va): b = s.rd(va, 4); return struct.unpack('<I', b)[0] if len(b) == 4 else 0
    def ustr(s, va):
        L, X, B = struct.unpack('<HHI', s.rd(va, 8).ljust(8, b'\0')); return s.rd(B, min(L, 520)).decode('utf-16le', 'replace')
    def mods(s, peb):
        r = []; h = s.u32(peb + 0xc)
        if not h: return r
        h += 0xc; e = s.u32(h); k = 0
        while e and e != h and k < 200:
            b = s.u32(e + 0x18)
            if b: r.append((b, s.u32(b + s.u32(b + 0x3c) + 0x50) or s.u32(e + 0x20), s.ustr(e + 0x2c)))
            e = s.u32(e); k += 1
        return sorted(r)
P = [Proc(d) for d in dirs]
if not P: sys.exit('no page directory found')
# kernel map of the first process: physical page -> kernel address
K = P[0]; rev = {}
for pdi in range(0x200, 0x400):
    if pdi in (0x300, 0x301): continue
    e = p32(K.d + pdi * 4)
    if not e & 1: continue
    if e & 0x80:
        for i in range(1024): rev.setdefault((e & 0xFFC00000) + i * 4096, (pdi << 22) + (i << 12))
        continue
    if (e & 0xFFFFF000) >= N: continue
    t = struct.unpack_from('<1024I', M, e & 0xFFFFF000)
    for i, v in enumerate(t):
        if v & 1: rev.setdefault(v & 0xFFFFF000, (pdi << 22) + (i << 12))
kp = sorted(p for p in rev if p < N)
# process objects: the page directory's address in KPROCESS
def findall(pat, pages, step=4):
    r = []
    for p in pages:
        i = M.find(pat, p, p + 4096)
        while i >= 0:
            if i % step == 0: r.append(rev[p] + (i - p))
            i = M.find(pat, i + 1, p + 4096)
    return r
for p in P:
    # NT 3.1 (build 511): KPROCESS has ThreadListHead 0x18 before DirectoryTableBase; KTHREAD (from its list entry) InitialStack +150h, KernelStack +154h, Teb +158h
    p.thr = {}
    for a in findall(struct.pack('<I', p.d), kp):
        h = a - 0x18; e = K.u32(h); k = 0
        if e < 0x80000000 or K.u32(e + 4) != h: continue
        while e != h and e >= 0x80000000 and k < 200: p.thr[K.u32(e + 0x158)] = (K.u32(e + 0x150), K.u32(e + 0x154)); e = K.u32(e); k += 1
def where(a, m):
    for b, s, n in m:
        if b <= a < b + s: return '%s+%x' % (n, a - b)
    return '%08x' % a
def iscall(p, v):
    pre = p.rd(v - 7, 7)
    return len(pre) == 7 and (pre[2] == 0xe8 or (pre[5] == 0xff and pre[6] & 0x38 == 0x10) or (pre[4] == 0xff and pre[5] & 0x38 == 0x10) or (pre[1] == 0xff and pre[2] & 0x38 == 0x10) or (pre[0] == 0xff and pre[1] & 0x38 == 0x10))
for p in P:
    tebs = [v for v in range(0x7ff00000, 0x7ffff000, 0x1000) if p.v2p(v) is not None and p.u32(v + 0x18) == v]
    if not tebs: continue
    peb = p.u32(tebs[-1] + 0x30)
    if p.u32(peb + 0xc) == 0: continue
    pp = p.u32(peb + 0x10); L = p.u32(pp + 0x38) & 0xffff; B = p.u32(pp + 0x3c); B = B + pp if B < 0x10000 else B
    name = p.rd(B, min(L, 400)).decode('utf-16le', 'replace')
    if want and not any(w.upper() in name.upper() for w in want): continue
    m = p.mods(peb); print('=== %s  cr3=%08x' % (name or '?', p.d))
    if '-m' in sys.argv: print('   ' + ' '.join('%s=%x' % (n, b) for b, s, n in m))
    for t in tebs:
        hi, lo = p.u32(t + 4), p.u32(t + 8); pid, tid = p.u32(t + 0x20), p.u32(t + 0x24); fr = None
        ist = p.thr.get(t, (0, 0))[0]
        k = K.rd(ist - 0x400, 0x400) if ist else b''
        if len(k) == 0x400:
            q = struct.unpack('<256I', k)
            for i in range(251, 8, -1):
                if q[i + 1] == 0x1b and q[i + 4] == 0x23 and q[i] < 0x80000000 and lo <= q[i + 3] < hi: fr = (q[i], q[i + 3], q[i - 2]); break
        sp = fr[1] if fr else lo
        line = []
        blk = p.rd(sp, min(hi - sp, 0x6000)) if hi > sp else b''
        for i in range(0, len(blk) - 3, 4):
            v = struct.unpack_from('<I', blk, i)[0]
            if any(b <= v < b + s for b, s, _ in m) and iscall(p, v): line.append(where(v, m))
            if len(line) >= int(os.environ.get('MAXC', '60')): break
        print('  tid %d teb %x stack %x-%x %s' % (tid, t, lo, hi, 'eip %s esp %x ebp %x' % (where(fr[0], m), fr[1], fr[2]) if fr else 'NO TRAP FRAME (running?)'))
        print('     ' + ' '.join(line))
if not os.environ.get('KEEP'): os.unlink(ram)
if '-dbg' in sys.argv:
    p = [q for q in P if q.d == int(os.environ['CR3'], 16)][0]
    for a in findall(struct.pack('<I', p.d), kp)[:20]: print('dir at %x :' % a, ' '.join('%08x' % v for v in struct.unpack('<40I', K.rd(a - 0x40, 160).ljust(160, b'\0'))))
    pat = struct.pack('<I', 0x7ffee000)
    for a in findall(pat, kp)[:40]: print('teb at %x :' % a, ' '.join('%08x' % v for v in struct.unpack('<16I', K.rd(a - 0x20, 64).ljust(64, b'\0'))))
if '-ks' in sys.argv:      # kernel stack of thread TID (env): addresses in the kernel image range
    for p in P:
        for t, (ist, kst) in getattr(p, 'thr', {}).items():
            if p.u32(t + 0x24) == int(os.environ['TID']) and p.u32(t + 0x20):
                k = K.rd(kst, ist - kst); print('thread %s kstack %x-%x' % (os.environ['TID'], kst, ist))
                print(' '.join('%08x' % v for v in struct.unpack('<%dI' % (len(k) // 4), k) if 0x80000000 <= v < 0x80400000))
