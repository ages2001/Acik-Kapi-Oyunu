#!/usr/bin/env python3
"""frz.py PID(hex): where every thread of a process of the running NT 3.1 guest stands (also one that waits): user EIP/ESP from
the trap frames, return addresses on its stack as module+offset.  Works on a copy of the guest's memory (pmemsave)."""
import json, socket, struct, sys, os, re
import numpy as np
VM = os.environ.get('VM', '/home/claude/vm/games'); PID = int(sys.argv[1], 16); IMG = '/tmp/games/ram.bin'
if len(sys.argv) < 3:
    s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); f = s.makefile('rw'); f.readline()
    def cmd(ex, **a):
        f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
        while True:
            r = json.loads(f.readline())
            if 'return' in r or 'error' in r: return r
    cmd('qmp_capabilities'); n = cmd('query-memory-size-summary')['return']['base-memory']
    if os.path.exists(IMG): os.unlink(IMG)
    cmd('stop'); print(cmd('pmemsave', val=0, size=n, filename=IMG)); cmd('cont')
m = np.memmap(IMG, dtype='<u4', mode='r'); np_ = len(m) // 1024; P = m.reshape(np_, 1024)
# TEBs: self pointer at +18h, pid at +20h
c = np.nonzero((P[:, 8] == PID) & ((P[:, 6] & 0xFFF) == 0) & (P[:, 6] >= 0x7F000000) & (P[:, 6] < 0x7FFF0000))[0]
teb = [(int(P[i, 6]), int(i)) for i in c]; print('TEBs:', [(hex(v), 'tid %x' % P[i, 9]) for v, i in teb])
if not teb: sys.exit()
cr3 = None
for va, pg in teb:
    if va >= 0x7ff00000 and len(teb) > 1 and PID == 0x14: pass
    pts = np.nonzero(((P[:, (va >> 12) & 0x3FF] >> 12) == pg) & ((P[:, (va >> 12) & 0x3FF] & 1) == 1))[0]
    for pt in pts:
        d = np.nonzero(((P[:, va >> 22] >> 12) == pt) & ((P[:, va >> 22] & 1) == 1))[0]
        for x in d:
            if (int(P[x, 0x300]) >> 12) == x: cr3 = int(x)
    if cr3 is not None: break
if cr3 is None: print('no page directory'); sys.exit()
def phys(v):
    e = int(P[cr3, v >> 22])
    if not e & 1: return None
    if e & 0x80: return (e & 0xFFC00000) | (v & 0x3FFFFF)
    t = int(P[e >> 12, (v >> 12) & 0x3FF])
    return ((t & 0xFFFFF000) | (v & 0xFFF)) if t & 1 else None
def mem(v, n):
    b = b''
    while n:
        k = min(n, 4096 - (v & 4095)); p = phys(v)
        if p is None or p + k > len(m) * 4: return b if b else None
        b += m[p >> 2:(p + k + 3) >> 2].tobytes()[p & 3:(p & 3) + k] if p & 3 == 0 else bytes(np.memmap(IMG, dtype='u1', mode='r', offset=0)[p:p + k]); v += k; n -= k
    return b
def u32(v): b = mem(v, 4); return struct.unpack('<I', b)[0] if b and len(b) == 4 else 0
M = []
peb = u32(va + 0x30); ldr = u32(peb + 0xC); head = ldr + 0xC; e = u32(head)
while e and e != head and len(M) < 90:
    b = mem(e, 0x38)
    if not b or len(b) < 0x38: break
    base, = struct.unpack_from('<I', b, 0x18); ln, = struct.unpack_from('<H', b, 0x2C); p, = struct.unpack_from('<I', b, 0x30); size = u32(base + u32(base + 0x3C) + 0x50) if base else 0
    nm = (mem(p, min(ln, 60)) or b'').decode('utf-16le', 'replace')
    if base: M.append((base, size or 0x100000, nm))
    e, = struct.unpack_from('<I', b, 0)
print('modules:', ' '.join('%s=%x' % (n, b) for b, z, n in M))
def where(v):
    for b, z, n in M:
        if b <= v < b + z: return '%s+%x' % (n, v - b)
live = set()                                   # physical pages the kernel's half of the address space maps now
for k in range(0x200, 0x400):
    e = int(P[cr3, k])
    if e & 1 and not e & 0x80 and k != 0x300 and (e >> 12) < np_:
        t = P[e >> 12]; live.update((t[(t & 1) == 1] >> 12).tolist())
for v, i in sorted(teb, reverse=True):
    base, lim, tid = int(P[i, 1]), int(P[i, 2]), int(P[i, 9])
    # trap frames: eip, 1B, eflags, esp (inside the stack), 23
    q = np.nonzero((m[1:-3] == 0x1B) & (m[4:] == 0x23) & (m[3:-1] >= lim) & (m[3:-1] < base))[0]
    fr = sorted(((int(m[k + 3]), int(m[k]), int(k) * 4) for k in q), key=lambda x: (not (x[2] >> 12) in live, -(x[2] & 0xFFF)))
    print('thread %x stack %x..%x' % (tid, lim, base))
    for sp, ip, pa in fr[:int(os.environ.get('NF', '2'))]:
        print('  user eip %08x %s esp %08x (frame at physical %x%s)' % (ip, where(ip), sp, pa, ', in use' if pa >> 12 in live else ''))
        b = mem(sp, min(0x500, base - sp)) or b''
        r = []
        for k in range(0, len(b) - 3, 4):
            a, = struct.unpack_from('<I', b, k); w = where(a)
            if w and a & 0xFFF: r.append('+%x %s' % (k, w))
        print('     ', ', '.join(r[:46]))
def pte(v):
    e = int(P[cr3, v >> 22]); return e, (int(P[e >> 12, (v >> 12) & 0x3FF]) if e & 1 else None)
for x in sys.argv[3:]:
    if x.startswith('f'):                       # fPHYS: the registers of that trap frame
        k = int(x[1:], 16) // 4; R = {n: int(m[k + o // 4]) for n, o in (('edi', -0x14), ('esi', -0x10), ('ebx', -0xC), ('ebp', -8), ('err', -4), ('eip', 0), ('efl', 8), ('esp', 12), ('ecx', -0x28), ('edx', -0x2C), ('eax', -0x24))}
        print(' '.join('%s=%08x' % z for z in R.items())); print('pde/pte of edi: %x %x' % tuple(z or 0 for z in pte(R['edi'])))
