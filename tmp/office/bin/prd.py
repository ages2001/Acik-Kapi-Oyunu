#!/usr/bin/env python3
"""prd.py PROGRAM VA COUNT [TID] : 32-bit words of a process's memory (from a copy of the guest's RAM); with several processes of that name all are tried"""
import sys, os, struct, subprocess, socket, json
VM = os.environ['VM']; MB = int(os.environ.get('MEM', '384')); ram = '/tmp/office/ram.bin'
subprocess.run(['python3', '/home/claude/sr/qmp.py', VM + '/q.sock', 'hmp', 'pmemsave 0 0x%x "%s"' % (MB << 20, ram)], capture_output=True)
src = open('/tmp/office/bin/tdump.py').read(); a = src.index('import mmap'); b = src.index('def where('); exec(src[a:b])
for p in P:
    tebs = [v for v in range(0x7ff00000, 0x7ffff000, 0x1000) if p.v2p(v) is not None and p.u32(v + 0x18) == v]
    if not tebs: continue
    peb = p.u32(tebs[-1] + 0x30); pp = p.u32(peb + 0x10); L = p.u32(pp + 0x38) & 0xffff; B = p.u32(pp + 0x3c); B = B + pp if B < 0x10000 else B
    nm = p.rd(B, min(L, 400)).decode('utf-16le', 'replace')
    if sys.argv[1].upper() not in nm.upper(): continue
    va = int(sys.argv[2], 16); n = int(sys.argv[3]); d = p.rd(va, n * 4); print(nm, 'pid', p.u32(tebs[-1] + 0x20), 'cr3 %x' % p.d, '%d bytes' % len(d))
    for i in range(0, len(d) - 3, 16): print('  %08x: %s  %s' % (va + i, ' '.join('%08x' % x for x in struct.unpack('<%dI' % (len(d[i:i + 16]) // 4), d[i:i + 16])), ''.join(chr(c) if 32 <= c < 127 else '.' for c in d[i:i + 16])))
os.unlink(ram)
