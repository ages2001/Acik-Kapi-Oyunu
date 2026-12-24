# livestk.py TEB(hex) N : N samples of a thread of the running guest while it is on the processor: EIP and stack as module+offset (memory read through QEMU's monitor, nothing dumped)
import socket, json, sys, time, re, os, struct
s = socket.socket(socket.AF_UNIX); s.connect(os.environ['VM'] + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities"); H = lambda c: cmd("human-monitor-command", **{"command-line": c})
def rd(a, n):
    o = []; t = H('x/%dwx 0x%x' % (n, a))
    for l in t.splitlines():
        if ':' in l and 'Cannot' not in l: o += [int(x, 16) for x in l.split(':')[1].split()]
    return o
def wstr(a, n): return b''.join(struct.pack('<I', x) for x in rd(a, (n + 3) // 4))[:n].decode('utf-16le', 'replace')
teb = int(sys.argv[1], 16); N = int(sys.argv[2]); mods = None; got = 0; t0 = time.time()
def mod(x):
    for b, z, n in mods:
        if b <= x < b + z: return '%s+%x' % (n, x - b)
while got < N and time.time() - t0 < 60:
    cmd('stop'); t = H('info registers'); g = lambda p: int(re.search(p, t).group(1), 16)
    if int(re.search(r'CPL=(\d)', t).group(1)) == 3 and g(r'FS =[0-9a-f]+ ([0-9a-f]+)') == teb:
        if mods is None:
            peb = rd(teb + 0x30, 1)[0]; ldr = rd(peb + 12, 1)[0]; h = ldr + 12; e = rd(h, 1)[0]; mods = []
            while e and e != h and len(mods) < 150:
                w = rd(e, 14)
                if len(w) < 14: print('list ends at %x' % e); break
                mods.append((w[6], w[8], wstr(w[12], w[11] & 0xFFFF))); e = w[0]
            print('modules:', ' '.join('%s=%x' % (n, b) for b, z, n in mods))
        esp = g(r'ESP=([0-9a-f]+)'); eip = g(r'EIP=([0-9a-f]+)'); st = rd(esp, 160)
        print('eip %x %s :' % (eip, mod(eip)), ' '.join('%s' % mod(x) for x in st if mod(x))[:700]); got += 1
    cmd('cont'); time.sleep(0.11)
cmd('cont')
