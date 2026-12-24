#!/usr/bin/env python3
"""slowmo.py [SHIFT|off] : let the running VM ($VM) go on with a clock that counts instructions (2^SHIFT ns each; 0 = 1000 MIPS)
The state goes to a file, a new QEMU with the same command line and -icount takes it in.  The guest notices nothing but that
the processor is as fast as its clock says: a frame that takes 10 s of the host's time takes less than a second of the guest's.
   off : back to the host's clock"""
import json, os, socket, struct, subprocess, sys, time, mmap
VM = os.environ['VM']; F = '/tmp/java/slowmo.bin'
sh = sys.argv[1] if len(sys.argv) > 1 else '0'
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'error' in r: sys.exit(ex + ': ' + r['error']['desc'])
        if 'return' in r: return r['return']
cmd('qmp_capabilities')
pid = [p for p in os.listdir('/proc') if p.isdigit() and os.path.exists('/proc/%s/cmdline' % p) and ('unix:%s/q.sock' % VM) in open('/proc/%s/cmdline' % p, errors='replace').read()]
assert len(pid) == 1, pid
args = open('/proc/%s/cmdline' % pid[0]).read().rstrip('\0').split('\0'); cwd = os.readlink('/proc/%s/cwd' % pid[0])
for o in ('-icount', '-incoming'):
    if o in args: i = args.index(o); del args[i:i + 2]
cmd('stop')
cmd('migrate-set-parameters', **{'max-bandwidth': 4 << 30})
t0 = time.time()
cmd('migrate', uri='exec:cat > ' + F)
while True:
    st = cmd('query-migrate')
    if st.get('status') in ('completed', 'failed', 'cancelled'): break
    time.sleep(0.3)
print('state saved: %s, %d MB, %.0f s' % (st['status'], os.path.getsize(F) >> 20, time.time() - t0), st.get('error-desc', ''))
if st['status'] != 'completed': cmd('cont'); sys.exit(1)
try: cmd('quit')
except Exception: pass
while os.path.exists('/proc/' + pid[0]) and open('/proc/%s/stat' % pid[0]).read().split(')')[1].split()[0] != 'Z': time.sleep(0.2)
# the clock: section "timer" version 2 = ticks offset, 8 unused bytes, clock offset (the guest's time now, ns)
with open(F, 'rb') as h:
    m = mmap.mmap(h.fileno(), 0, access=mmap.ACCESS_READ)
    k = m.rfind(b'\x05timer' + struct.pack('>II', 0, 2)); assert k > 0
    a = k + 6 + 8; now = struct.unpack('>q', m[a + 16:a + 24])[0]; e = a + 24
    print('guest clock %.1f s, next bytes %s' % (now / 1e9, m[e:e + 24].hex()))
    q = e; cut = e
    if m[q] == 5:                                       # an icount subsection is there already (it was a slow run): take it out
        n = m[q + 1]; assert m[q + 2:q + 2 + n] == b'timer/icount', m[q:q + 20]
        bias, cnt = struct.unpack('>qq', m[q + 6 + n:q + 22 + n]); cut = q + 22 + n
        while m[cut] == 5:                              # warp timer, adjust timers, shift
            n = m[cut + 1]; nm = m[cut + 2:cut + 2 + n]; ln = {b'timer/icount/warp_timer': 8, b'timer/icount/timers': 24, b'timer/icount/shift': 2}[nm]; cut += 6 + n + ln
        print('was slow: bias %d, count %d' % (bias, cnt))
    m.close()
ins = b''
if sh != 'off': ins = b'\x05' + bytes([len(b'timer/icount')]) + b'timer/icount' + struct.pack('>Iqq', 1, now, 0); args += ['-icount', 'shift=%s,sleep=on' % sh]
open(F + '.ins', 'wb').write(ins)
args += ['-incoming', 'exec:head -c %d %s; cat %s.ins; tail -c +%d %s' % (e, F, F, cut + 1, F)]
try: os.unlink(VM + '/q.sock')
except OSError: pass
subprocess.Popen(args, cwd=cwd, stdout=open(VM + '/qemu.log', 'w'), stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
while not os.path.exists(VM + '/q.sock'): time.sleep(0.2)
time.sleep(0.5)
s = socket.socket(socket.AF_UNIX); s.connect(VM + '/q.sock'); f = s.makefile('rw'); f.readline(); cmd('qmp_capabilities')
for i in range(600):
    st = cmd('query-status')
    if st['status'] not in ('inmigrate',): break
    time.sleep(0.3)
print('new machine:', st['status'], '%.0f s' % (time.time() - t0))
if st['status'] in ('paused', 'postmigrate', 'prelaunch'): cmd('cont'); print(cmd('query-status')['status'])
time.sleep(2); os.unlink(F); os.unlink(F + '.ins')
print(open(VM + '/qemu.log').read()[-600:])
