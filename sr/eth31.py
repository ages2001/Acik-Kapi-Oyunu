#!/usr/bin/env python3
"""eth31.py VMNAME PID [TID] - all threads of a process of NT 3.1 from the kernel's ETHREADs (also paged-out TEBs):
finds each CLIENT_ID (pid, tid) in memory, learns the place of Teb / InitialStack from the neighbours and prints
the user registers of the trap frame at the top of the kernel stack."""
import sys, os, struct, mmap, json, socket
VM = '/home/claude/vm/' + sys.argv[1]; pid = int(sys.argv[2], 16); F = '/dev/shm/eth31.%d' % os.getpid()
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); f = s.makefile('rw'); f.readline()
def q(c, **a):
    f.write(json.dumps({'execute': c, 'arguments': a} if a else {'execute': c}) + '\n'); f.flush()
    while 1:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
q('qmp_capabilities'); n = q('query-memory-size-summary')['return']['base-memory']; q('pmemsave', val=0, size=n, filename=F); s.close()
M = mmap.mmap(os.open(F, os.O_RDONLY), n, prot=mmap.PROT_READ); os.unlink(F)
u = lambda a: struct.unpack_from('<I', M, a)[0] if 0 <= a < n - 4 else 0
for t in range(1, 0x400) if len(sys.argv) < 4 else [int(sys.argv[3], 16)]:
    pat = struct.pack('<II', pid, t); i = M.find(pat)
    while i >= 0:
        if i % 4 == 0 and i > 0x300:
            if os.environ.get("RAW"): print("%x at phys %x: " % (t, i), " ".join("%08x" % u(i + 4 * j) for j in range(-6, 6)))
            for k in range(i - 0x300, i, 4):                     # KTHREAD: DISPATCHER_HEADER type 6, size
                h = u(k)
                if h & 0xFFFF == 6 and (h >> 16) & 0xFF in range(0x40, 0xB0) and u(k + 8) & 0x80000000 and u(k + 12) & 0x80000000:
                    print('tid %x ETHREAD phys %x cid at +%x' % (t, k, i - k)); print('   ' + ' '.join('%08x' % u(k + 4 * j) for j in range(0, 48)))
        i = M.find(pat, i + 4)
