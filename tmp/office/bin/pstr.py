#!/usr/bin/env python3
"""pstr.py PROGRAM [MIN [REGEX]] : UTF-16 strings in the private memory (below 40000000h, no modules) of a process of the guest"""
import sys, os, re, struct, socket, json, mmap
os.environ['KEEP'] = ''
NAME = sys.argv[1].upper(); MIN = int(sys.argv[2]) if len(sys.argv) > 2 else 12; RX = re.compile(sys.argv[3], re.I) if len(sys.argv) > 3 else None
VM = os.environ['VM']; ram = '/tmp/office/ram.bin'; MB = int(os.environ.get('MEM', '384'))
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); F = s.makefile('rw'); F.readline(); F.write('{"execute":"qmp_capabilities"}\n'); F.flush(); F.readline()
def hmp(c):
    F.write(json.dumps({"execute": "human-monitor-command", "arguments": {"command-line": c}}) + "\n"); F.flush()
    while True:
        r = json.loads(F.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
hmp('pmemsave 0 0x%x "%s"' % (MB << 20, ram))
src = open('/tmp/office/bin/tdump.py').read(); a = src.index('import mmap'); b = src.index('def where('); exec(src[a:b].replace("sys.exit('no page directory found')", "sys.exit('no directory')"))
sel = None
for p in P:
    tebs = [v for v in range(0x7ff00000, 0x7ffff000, 0x1000) if p.v2p(v) is not None and p.u32(v + 0x18) == v]
    if not tebs: continue
    peb = p.u32(tebs[-1] + 0x30)
    if p.u32(peb + 0xc) == 0: continue
    pp = p.u32(peb + 0x10); L = p.u32(pp + 0x38) & 0xffff; B = p.u32(pp + 0x3c); B = B + pp if B < 0x10000 else B
    nm = p.rd(B, min(L, 400)).decode('utf-16le', 'replace')
    if NAME in nm.upper(): sel = (p, peb, nm)
if not sel: sys.exit('no process ' + NAME)
p, peb, nm = sel; mods = p.mods(peb); print(nm)
rx = re.compile(rb'(?:[\x20-\x7e\xa0-\xff\x09\x0a\x0d]\x00){%d,}' % MIN); seen = set()
va = 0x10000
while va < 0x40000000:
    if p.v2p(va) is None: va += 4096; continue
    st = va; buf = b''
    while va < 0x40000000 and p.v2p(va) is not None and len(buf) < 0x400000: buf += p.rd(va, 4096); va += 4096
    for m in rx.finditer(buf):
        t = m.group().decode('utf-16le')
        if t in seen or (RX and not RX.search(t)): continue
        seen.add(t); print('%08x %r' % (st + m.start(), t[:400]))
try: os.unlink(ram)
except OSError: pass
