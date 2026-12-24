"""stk.py N TEB : N samples of one thread in user mode: EIP and the return addresses on its stack, by module (modules found in memory)"""
import socket, json, sys, re, os, collections, struct
s = socket.socket(socket.AF_UNIX); s.connect(os.environ.get('VM','/home/claude/vm/games') + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities"); H = lambda c: cmd("human-monitor-command", **{"command-line": c})
def rd(a, n):
    r = H('x /%dxw 0x%x' % (n, a)); return [] if 'annot' in r else [int(x, 16) for l in r.splitlines() for x in re.findall(r'0x([0-9a-f]{8})', l.split(':', 1)[1])]
mods = None
def modules():
    peb = rd(teb + 0x30, 1)[0]; ldr = rd(peb + 0xC, 1)[0]; h = ldr + 0xC; e = rd(h, 1)[0]; out = []
    while e != h and len(out) < 200:
        v = rd(e, 14)
        if len(v) < 14: break
        n = rd(v[12], (v[11] & 0xffff) // 4 + 1); t = b''.join(struct.pack('<I', x) for x in n)[:v[11] & 0xffff].decode('utf-16le', 'replace')
        out.append((v[6], {'winsrv.dll':0x180000,'ntdll.dll':0x5c000,'USER32.dll':0x60000,'CSRSRV.dll':0x10000,'vga.dll':0x20000,'GDI32.dll':0x30000}.get(t,0), t)); e = v[0]
    return out
def nm(a):
    for b, z, t in mods:
        if b <= a < b + z: return '%s+%x' % (t, a - b)
want = int(sys.argv[2], 16); got = 0
for i in range(20000):
    cmd('stop'); t = H('info registers'); g = lambda p: int(re.search(p, t).group(1), 16)
    teb = g(r'FS =[0-9a-f]+ ([0-9a-f]+)')
    if 'CPL=3' in t and teb == want:
        if mods is None: mods = modules(); print(len(mods), 'modules')
        esp = g(r'ESP=([0-9a-f]+)'); st = rd(esp, 160); print('--', nm(g(r'EIP=([0-9a-f]+)')) or hex(g(r'EIP=([0-9a-f]+)')), '|', ' < '.join(x for x in (nm(v) for v in st) if x and not x.lower().startswith('ntdll'))[:700]); got += 1
    cmd('cont')
    if got >= int(sys.argv[1]): break
