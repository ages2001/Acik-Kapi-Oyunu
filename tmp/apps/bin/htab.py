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

import json
pid=int(os.environ['PID'])
for p in P:
    tebs=[v for v in range(0x7ff00000,0x7ffff000,0x1000) if p.v2p(v) is not None and p.u32(v+0x18)==v]
    if not tebs or p.u32(tebs[-1]+0x20)!=pid: continue
    m=p.mods(p.u32(tebs[-1]+0x30)); sh=[b for b,s_,n in m if n.upper().startswith('REXSHIM')][0]
    print('pid',pid,'cr3 %x REXSHIM %x'%(p.d,sh))
    a0=int(os.environ['PB'],16)+sh
    for i in range(61):
        w=struct.unpack('<6I',p.rd(a0+24*i,24).ljust(24,b'\0'))
        if w[4] or w[1]!=0xffffffff: print('%2d dbg %08x lock %d rec %d owner %x sem %x'%(i,w[0],struct.unpack('<i',struct.pack('<I',w[1]))[0],w[2],w[3],w[4]))
    for a in findall(struct.pack('<I',p.d),kp):
        h=a-0x18; e=K.u32(h)
        if e<0x80000000 or K.u32(e+4)!=h: continue
        print('KPROCESS list at %x'%h)
        w=struct.unpack('<128I',K.rd(h-0x20,512).ljust(512,b'\0'))
        for i in range(0,128,8): print('%4x: '%(i*4-0x20)+' '.join('%08x'%v for v in w[i:i+8]))
