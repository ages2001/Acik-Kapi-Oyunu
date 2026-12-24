# samp.py - gdb side: samples what the guest runs: process, module+offset (VM=..., N=20 samples, PN= only that process with its call chain)
import gdb, os, time, threading
src = open('/home/claude/sr/ntg.py').read().split("A = json.load")[0]
os.environ.setdefault('OUT', os.environ.get('VM', '/home/claude/vm/C') + '/samp.out')
exec(src)
N = int(os.environ.get('N', '20'))
import socket, json as J
def qmpcmd(*cmds):
    s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); f = s.makefile('rw')
    f.readline()
    for c in ('qmp_capabilities',) + cmds:
        f.write(J.dumps({'execute': c}) + '\n'); f.flush()
        while True:
            r = J.loads(f.readline())
            if 'return' in r or 'error' in r: break
    s.close()
for i in range(N):
    t = threading.Timer(0.15, lambda: qmpcmd('stop')); t.start()
    try: gdb.execute('continue', to_string=True)
    except Exception as e: w('stop %s' % e); break
    t.join()
    pn = pname(); eip = reg('eip'); m = mods() if eip < 0x80000000 else []
    w('%-40s eip %08x %s' % (pn[-40:], eip, where(eip, m) if m else 'kernel'))
    if m and (not PN or PN in pn) and os.environ.get('CHAIN'): w('    ' + chain(reg('esp'), m, 700, 60))
out.close(); gdb.execute('detach')
qmpcmd('cont')
