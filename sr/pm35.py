#!/usr/bin/env python3
"""thr35.py VMNAME [PROCESS [FRAMES]] - where the threads of a process wait (NT 3.51 guest, x86, running or stopped)
Reads the guest's memory once (QEMU pmemsave, into /dev/shm), finds the page
directories, the process by a part of its program's name, its TEBs, and each
thread's user registers in the trap frame on its kernel stack; then follows EBP.
Without PROCESS: the list of processes.  STK=1: also every code address on the stack."""
import sys, os, struct, mmap, json, socket, bisect
VM = "/home/claude/vm/" + sys.argv[1]
F = "/dev/shm/pm35.%d" % os.getpid()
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
p=P(int(sys.argv[2],16))
for a in sys.argv[3:]:
    a,_,k=a.partition(':'); a=int(a,16); k=int(k or '8',16)
    b=p.r(a,k*4); w=struct.unpack('<%dI'%(len(b)//4),b[:len(b)//4*4])
    for i in range(0,len(w),8): print('%08x: '%(a+i*4)+' '.join('%08x'%x for x in w[i:i+8]))
