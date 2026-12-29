#!/usr/bin/env python3
"""vx.py - REX64's test machines: a Windows that has started and logged on is kept as a state, each test begins from it in seconds
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

    vx.py base NAME                    start the system from its disk (overlay), log on, start the agent, keep the state
    vx.py run NAME [opts] CMD          from the state: files to C:\\J, run CMD there, print its output
       -G        SYSTEM64's OpenGL     -R        REX64.EXE and SYSTEM64      -f FILE   a file for C:\\J (several; FILE=NAME8.3)      -t SECS  -s PNG  picture at the end   -S SECS PNG  picture after SECS   -w  visible window (no output)   -k  leave the machine on
       -D DIR=C:\\DEST  a folder      -K "keys"  qmp.py arguments before the picture
    vx.py more NAME [opts] CMD         the same in the machine left on with -k
    vx.py keep NAME                    the last part of base, for a machine brought by hand to where A:\\AGENT.EXE runs
    vx.py q NAME ...                   qmp.py arguments ; vx.py kill NAME
Systems: see T.  VX_RUN=DIR: where a test writes (default: memory).  VX_VGA=cirrus: a card Windows 2000 and NT 4.0 have a driver for (1024x768).  VX_NIC=user,model=rtl8139,restrict=on,guestfwd=...: a network card (needs its own base).  VX_TB=224: room for the code of large programs (LLVM in SYSTEM64's OpenGL does not fit in 64 MB).  The environment VX_CPU / VX_SMP / VX_ARGS changes the machine (needs its own base: NAME_TAG).
"""
import os, sys, subprocess, time, struct, shutil
VM = os.environ.get('VM', '/home/claude/vm/x64'); SR = '/home/claude/sr'; HERE = os.path.dirname(os.path.abspath(__file__)); TMP = '/tmp/x64'; B = os.path.abspath(HERE + '/../../bin/x86')
T = {   # disk, format, memory, processor, logon keys, run keys
 'nt31': dict(disk='/home/claude/vm/base/w31.raw', fmt='raw', mem=256, cpu='core2duo', kind='nt31', d='/home/claude/vm/base/d351.raw'),
 'nt31c': dict(disk='/home/claude/vm/base/w31.raw', fmt='raw', mem=256, cpu='coreduo', kind='nt31', d='/home/claude/vm/base/d351.raw'),
 'xp': dict(disk='/home/claude/vm/x64/xp.qcow2', fmt='qcow2', mem=192, cpu='core2duo', kind='xp', args='-global apic.vapic=off'),
 'nt4': dict(disk='/home/claude/vm/nt/nt4/nt4.raw', fmt='raw', mem=192, cpu='core2duo,level=2', kind='nt4', d='/home/claude/vm/nt/nt4/d.raw'),      # (service pack 1: it stops with a processor that says more about itself)
 'nt351': dict(disk='/dev/shm/x64/n351/c.raw', fmt='raw', mem=128, cpu='core2duo', kind='nt31', args='-global apic.vapic=off'),      # a private copy of images/ntx/nt351big.raw: MP kernel, HALMPS, the loader pair of NTCPUPAE (its MP table; without it one processor)
 'nt31m': dict(disk='/dev/shm/x64/m31/c.raw', fmt='raw', mem=256, cpu='core2duo', kind='nt31', args='-global apic.vapic=off'),      # a private copy with the multiprocessor kernel and HAL (NTCPUPAE): nt31m_2, nt31m_4 with VX_SMP
 'nt31p': dict(disk='/home/claude/vm/base/w31.raw', fmt='raw', mem=256, cpu='core2duo', kind='nt31', d='/home/claude/vm/x64/n31/n.raw', args='-global apic.vapic=off'),      # to make the next one: NT 3.1 with a partition that becomes NTFS
 'nt31f': dict(disk='/home/claude/vm/x64/n31/c.qcow2', fmt='qcow2', mem=256, cpu='core2duo', kind='nt31', d='/home/claude/vm/x64/n31/n.qcow2', dfmt='qcow2', args='-global apic.vapic=off'),      # NT 3.1 with programs on an NTFS drive D:, WINVBE
 'w2k': dict(disk='/home/claude/vm/x64/w2k/w2k.qcow2', fmt='qcow2', mem=192, cpu='core2duo', kind='w2k', d='/home/claude/vm/nt/w2k/d.raw', args='-global apic.vapic=off'),
 'w2kf': dict(disk='/home/claude/vm/x64/w2k/w2kf.qcow2', fmt='qcow2', mem=512, cpu='core2duo', kind='w2k', d='/home/claude/vm/x64/w2k/d.qcow2', dfmt='qcow2', args='-global apic.vapic=off'),      # with a paging file on D: (Firefox)
 'w2ks': dict(disk='/home/claude/vm/lw2k/base.qcow2', fmt='qcow2', mem=512, cpu='core2duo', kind='w2k', args='-global apic.vapic=off'),      # Windows 2000 with service pack 4 (the others have none)
 'xpc': dict(disk='/home/claude/vm/x64/xp.qcow2', fmt='qcow2', mem=192, cpu='coreduo', kind='xp'),
}
GL = ('OPENGL32.DLL', 'REXGAL3.DLL', 'REXGLA.DLL')
def d(n): p = VM + '/' + n; os.makedirs(p, exist_ok=True); return p
def rd(n): p = os.environ.get('VX_RUN', '/dev/shm/x64') + '/' + n; os.makedirs(p, exist_ok=True); return p      # what a test writes: in memory
def drop(n):
    for x in ('run.qcow2', 'rund.qcow2'):
        if os.path.exists(rd(n) + '/' + x): os.unlink(rd(n) + '/' + x)
def cfg(n): return T[n.split('_')[0]]
def qmp(n, *a): r = subprocess.run(['python3', SR + '/qmp.py', d(n) + '/q.sock'] + [str(x) for x in a], capture_output=True, text=True); return r.stdout + r.stderr
def pids(n): return subprocess.run(['pgrep', '-f', 'qemu-system.*%s/q.sock' % d(n)], capture_output=True, text=True).stdout.split()
def kill(n):
    if pids(n): qmp(n, 'quit')
    t = time.time()
    while pids(n) and time.time() - t < 8: time.sleep(0.2)
    for p in pids(n): os.kill(int(p), 9)
    drop(n)
def nic():
    v = os.environ.get('VX_NIC', 'none')
    if v != 'none' and 'restrict=on' not in v: sys.exit('VX_NIC without restrict=on')      # the guest's only way out is what guestfwd names
    return v
def start(n, cdisk, extra=()):
    c = cfg(n); D = d(n)
    if os.path.exists(D + '/q.sock'): os.unlink(D + '/q.sock')
    if not os.path.exists(D + '/job.raw'): open(D + '/job.raw', 'wb').truncate(48 << 20)
    cmd = [os.environ.get('VX_QEMU', '/home/claude/vm/x64/qemu/run64.sh' if os.path.exists('/home/claude/vm/x64/qemu/run64.sh') else '/opt/qemu-fpu/run64.sh'), '-M', 'pc', '-accel', 'tcg,thread=%s,tb-size=%s' % (os.environ.get('VX_THREAD', 'multi'), os.environ.get('VX_TB', '64')) if os.environ.get('VX_SMP') else 'tcg,tb-size=' + os.environ.get('VX_TB', '64'), '-m', os.environ.get('VX_MEM', str(c['mem'])), '-cpu', os.environ.get('VX_CPU', c['cpu']), '-smp', os.environ.get('VX_SMP', '1'), '-vga', os.environ.get('VX_VGA', 'std'), '-display', 'none', '-rtc', 'base=localtime' + (',driftfix=slew' if os.environ.get('VX_SMP') else ''), '-nic', nic(),
           '-qmp', 'unix:%s/q.sock,server,nowait' % D, '-drive', 'file=%s,format=qcow2,if=ide,index=0,cache=unsafe' % cdisk, '-drive', 'file=%s/job.raw,format=raw,if=ide,index=%d,cache=unsafe' % (D, 2 if c.get('d') else 1),
           '-drive', 'file=%s/flop.img,format=raw,if=floppy,index=0' % D, '-serial', 'file:%s/serial.txt' % D, '-debugcon', 'file:%s/debug.txt' % D, '-d', 'cpu_reset,guest_errors', '-D', D + '/qlog.txt'] + (os.environ.get('VX_ARGS', '') + ' ' + c.get('args', '')).split() + list(extra)
    if c.get('d'): cmd += ['-drive', 'file=%s,format=qcow2,if=ide,index=1,cache=unsafe' % cdisk.replace('.qcow2', 'd.qcow2')]      # its own second disk (NT 3.1's set-up of disks wants it)
    if '/opt/qemu-fpu/' in cmd[0]: cmd = [x + ',aio=io_uring' if x.endswith('cache=unsafe') else x for x in cmd]      # (faster; not every build of QEMU has it)
    if os.environ.get('VX_GATE') and subprocess.run([os.environ['VX_GATE'], os.environ.get('VX_MEM') or str(c['mem'])]).returncode: sys.exit('no memory for a guest now')      # a program that waits for room
    subprocess.Popen(cmd, stdout=open(D + '/qemu.log', 'w'), stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
    t = time.time()
    while not os.path.exists(D + '/q.sock') and time.time() - t < 20: time.sleep(0.1)
def grab(n):
    from PIL import Image
    f = TMP + '/g.png'; qmp(n, 'shot', f)
    try: im = Image.open(f).convert('RGB'); im.load(); return im
    except Exception: return None
def diff(a, b):
    from PIL import ImageChops
    if a is None or b is None or a.size != b.size: return 1.0
    return ImageChops.difference(a, b).convert('L').point(lambda v: 255 if v > 24 else 0).histogram()[255] / float(a.size[0] * a.size[1])
def settle(n, s, mx):
    last = grab(n); t0 = t = time.time()
    while time.time() - t0 < mx:
        time.sleep(1); im = grab(n)
        if diff(im, last) > 0.0004: last = im; t = time.time()
        elif time.time() - t >= s: return True
    return False
def seq(n): return struct.unpack('<I', open(d(n) + '/job.raw', 'rb').read(8)[4:])[0]
def post(n, cmd, files=(), show=0, wait=60):
    D = d(n); s = seq(n) + 1; f = open(D + '/job.raw', 'r+b'); sec = 64; ents = b''
    for x in files:
        src, _, nm = x.partition('='); b = open(src, 'rb').read(); nm = nm or os.path.basename(src).upper(); len(nm) < 56 or sys.exit('path too long for the agent (55 characters): ' + nm); f.seek(sec * 512); f.write(b); ents += struct.pack('<56sII', nm.encode(), sec, len(b)); sec += (len(b) + 511) // 512
    if sec > 0x10000: sys.exit('too much data')
    f.seek(1024); f.write(ents.ljust(8192, b'\0')); f.seek(8192 + 0); f.flush(); f.seek(16 * 512) ; f.flush()
    f.seek(0); f.write((b'RJOB' + struct.pack('<IIIII', s, len(files), show, wait * 1000, 8 << 20) + cmd.encode()).ljust(512, b'\0')); f.close(); return s
def result(n, s, mx):
    D = d(n); t = time.time()
    while time.time() - t < mx:
        f = open(D + '/job.raw', 'rb'); f.seek(8192); m, q, code, size, st = struct.unpack('<4sIIII', f.read(20))
        if m == b'RDON' and q == s and st == 2: f.seek(0x10000 * 512); return code, f.read(size)
        if not pids(n): return None, b'(the machine is off)'
        time.sleep(0.3)
    return None, b'(no answer)'
def mark(n, f):                                                           # what REXLDR does at set-up (rex64_mark): the program's version is that of the Windows it is on
    v = {'nt4': (4, 0), 'w2k': (5, 0), 'xp': (5, 1)}.get(cfg(n)['kind'])
    if not v: return f
    b = bytearray(open(f, 'rb').read()); pe = struct.unpack_from('<I', b, 60)[0]; struct.pack_into('<HH', b, pe + 64, *v); struct.pack_into('<HH', b, pe + 72, *v)
    o = '%s/%s' % (rd(n), os.path.basename(f)); open(o, 'wb').write(b); return o
def over(new, old, fmt):
    if os.path.exists(new): os.unlink(new)
    subprocess.run(['qemu-img', 'create', '-q', '-f', 'qcow2', '-F', fmt, '-b', old, new], check=True)
def stamp(n): return ' '.join('%s:%d:%d' % (f, os.stat(f).st_size, os.stat(f).st_mtime) for f in [cfg(n)['disk']] + ([cfg(n)['d']] if cfg(n).get('d') else []))
def newjob(n):
    f = open(d(n) + '/job.raw', 'wb'); f.truncate(48 << 20); f.write(b'RJOB'); f.close()
def base(n):
    c = cfg(n); D = d(n); kill(n); b = D + '/base.qcow2'; st0 = stamp(n)
    over(b, c['disk'], c['fmt'])
    if c.get('d'): over(D + '/based.qcow2', c['d'], c.get('dfmt', 'raw'))
    subprocess.run(['i686-w64-mingw32-gcc', '-O1', '-nostdlib', '-fno-builtin', '-Wl,-e,_start@0', '-Wl,--subsystem,windows:3.10', '-o', TMP + '/AGENT.EXE', HERE + '/agent.c', '-lkernel32'], check=True)
    subprocess.run(['mformat', '-C', '-f', '1440', '-i', D + '/flop.img', '::'], check=True); subprocess.run(['mcopy', '-o', '-i', D + '/flop.img', TMP + '/AGENT.EXE', '::/'], check=True)
    newjob(n); start(n, b); t0 = time.time()
    if c['kind'] == 'nt31':
        from PIL import Image
        r = Image.open(SR + '/ref/logon31.png').convert('RGB').crop((150, 150, 490, 330))
        r5 = Image.open(SR + '/ref/logon35.png').convert('RGB').crop((187, 126, 453, 224))
        while time.time() - t0 < 400:
            im = grab(n)
            if im is not None and im.size[0] > 640 and im.size[1] >= 480: a, b_ = (im.size[0] - 640) // 2, (im.size[1] - 480) // 2; im = im.crop((a, b_, a + 640, b_ + 480))      # a larger screen: the box is in its middle
            if im is not None and im.size == (640, 480) and diff(im.crop((187, 126, 453, 224)), r5) < 0.02: break
            if im is not None and im.size == (640, 480) and diff(im.crop((150, 150, 490, 330)), r) < 0.03: break
            if im is not None and im.size == (720, 400) and time.time() - t0 > 25 and im.getpixel((2, 380)) == (0, 0, 168) and b'STOP' in open(D + '/serial.txt', 'rb').read()[-60000:]: qmp(n, 'shot', D + '/boot.png'); sys.exit('STOP screen: %s/boot.png' % D)
            time.sleep(2)
        else: qmp(n, 'shot', D + '/boot.png'); sys.exit('no logon screen: %s/boot.png' % D)
        qmp(n, 'key', 'ctrl-alt-delete', 'wait', 4, 'type', 'rex', 'wait', 1, 'key', 'ret'); time.sleep(8); settle(n, 6, 90)
        qmp(n, 'key', 'alt-f', 'wait', 2, 'key', 'r', 'wait', 2, 'type', 'a:\\agent.exe', 'wait', 1, 'key', 'ret')
    elif c['kind'] in ('nt4', 'w2k'):                                       # a grey task bar
        def bar():
            im = grab(n); g = [im.getpixel((x, im.size[1] - 12)) for x in (330, 420)] if im is not None and im.size[1] >= 480 else []
            return len(g) == 2 and all(min(v) > 180 and max(v) - min(v) < 14 for v in g) and max(im.getpixel((330, im.size[1] - 60))) - min(im.getpixel((330, im.size[1] - 60))) > 20
        if c['kind'] == 'nt4':
            time.sleep(45); settle(n, 12, 300); qmp(n, 'shot', D + '/logon.png', 'key', 'ctrl-alt-delete', 'wait', 6, 'key', 'ret')      # (no password)
        while time.time() - t0 < 520 and not bar(): time.sleep(3)
        settle(n, 15, 200); qmp(n, 'shot', D + '/boot.png'); qmp(n, 'key', 'ctrl-esc', 'wait', 3, 'key', 'r', 'wait', 4, 'type', 'a:\\agent.exe', 'wait', 1, 'key', 'ret')
    else:
        while time.time() - t0 < 520:                                      # the task bar with its green button
            im = grab(n)
            if im is not None and im.size[1] >= 480: g = im.getpixel((10, im.size[1] - 10)); bl = im.getpixel((230, im.size[1] - 15))
            if im is not None and im.size[1] >= 480 and g[1] > 100 > g[0] and bl[2] > 180 and bl[0] < 90: break
            time.sleep(3)
        time.sleep(20); settle(n, 12, 200); qmp(n, 'shot', D + '/boot.png'); qmp(n, 'key', 'meta_l-r', 'wait', 15 if os.environ.get('VX_SMP') else 4, 'type', 'a:\\agent.exe', 'wait', 1, 'key', 'ret')
    fin(n, st0, t0)
def fin(n, st0, t0):                                                    # the agent is on its way: the state is kept (vx.py keep NAME: for a system one has brought to that point by hand)
    c = cfg(n); D = d(n); b = D + '/base.qcow2'
    for k in range(int(os.environ.get('VX_TRY', 3))):
        time.sleep(6); settle(n, 4, 60); s = post(n, 'cmd /c ver', wait=30); r = result(n, s, 30); print(r)
        if r[0] == 0:
            if os.environ.get('VX_STAY'): print('it runs, freshly started (vx.py more %s ...)' % n); return      # sound cards do not get their interrupts after a restored state
            if os.environ.get('VX_FIRST'): x = os.environ['VX_FIRST']; print(result(n, post(n, 'C:\\J\\' + os.path.basename(x).upper(), [x], wait=60), 90)[1].decode('latin1'))      # a program on the freshly started system
            break
        qmp(n, 'key', 'esc', 'wait', 3, *(['key', 'alt-f', 'wait', 2, 'key', 'r'] if c['kind'] == 'nt31' else ['key', 'meta_l-r'] if c['kind'] == 'xp' else ['key', 'ctrl-esc', 'wait', 3, 'key', 'r']), 'wait', 15 if os.environ.get('VX_SMP') else 6, 'type', 'a:\\agent.exe', 'wait', 1, 'key', 'ret')
    else: qmp(n, 'shot', D + '/boot.png'); kill(n); sys.exit('the agent does not answer: %s/boot.png' % D)
    qmp(n, 'shot', D + '/boot.png')
    qmp(n, 'hmp', 'change floppy0 %s/flop.img raw' % D); time.sleep(1)
    qmp(n, 'hmp', 'stop'); qmp(n, 'hmp', 'migrate_set_parameter max-bandwidth 10G'); print(qmp(n, 'hmp', 'migrate "exec:gzip -1 > %s/state.gz"' % D)); t = time.time()
    while time.time() - t < 200 and 'completed' not in qmp(n, 'hmp', 'info migrate'): time.sleep(1)
    print(qmp(n, 'hmp', 'info migrate').strip()[:200]); shutil.copy(D + '/job.raw', D + '/job0.raw') if 0 else None; kill(n); open(D + '/seq0', 'w').write(str(seq(n)))
    if stamp(n) != st0: sys.exit('the disk under %s was written to while the base was made: do it again' % n)
    open(D + '/backing', 'w').write(st0)
    print('base ready after %.0f s: ' % (time.time() - t0), os.path.getsize(D + '/state.gz') >> 20, 'MB state,', os.path.getsize(b) >> 20, 'MB disk')
def run(n, a, more=False):
    files, tmo, pics, show, keep, keys, trees, joins = [], 60, [], 0, more, None, [], []
    while a and a[0][0] == '-':
        o = a.pop(0)
        if o == '-f': files.append(a.pop(0))
        elif o == '-R':                                                  # into the folder of the RetroExtender the disk has
            r = 'C:\\REXAPPS\\REX\\'; M = '/home/claude/RetroExtender/bin/x86'
            files += ['%s=%sREX64\\%s' % (mark(n, B + '/' + x) if x[-3:] == 'EXE' else B + '/' + x, r, x) for x in ('REX64.EXE', 'REX64W.EXE', 'REX64.SYS')] + ['%s/SYSTEM64/%s=%sREX64\\SYSTEM64\\%s' % (B, x, r, x) for x in sorted(os.listdir(B + '/SYSTEM64')) if x not in GL]
            files += ['%s/%s=%s%s' % (B if os.path.exists(B + '/' + x) else M, x, r, x.upper()) for x in ('REXSHIM.dll', 'REXCORE.dll', 'REXLDR.exe', 'REXLDR.com')]
        elif o == '-G':                                                  # OpenGL of SYSTEM64 (Mesa); the big one in parts, put together by COPY /B
            q = 'C:\\REXAPPS\\REX\\REX64\\SYSTEM64\\'; big = open(B + '/SYSTEM64/REXGAL3.DLL', 'rb').read(); m = 27 << 20; gl = [q + 'G%d.BIN' % i for i in range((len(big) + m - 1) // m)]
            for i, x in enumerate(gl): open(TMP + '/G%d.BIN' % i, 'wb').write(big[i * m:i * m + m]); trees.append((TMP + '/G%d.BIN' % i, x))
            trees += [(B + '/SYSTEM64/' + x, q + x) for x in GL if x != 'REXGAL3.DLL']; joins.append('cmd /c copy /b ' + '+'.join(gl) + ' ' + q + 'REXGAL3.DLL')
        elif o == '-D':                                                  # a whole folder: DIR=C:\\DEST
            p, _, q = a.pop(0).partition('='); t = [(os.path.join(w, x), q + os.path.join(w, x)[len(p):].replace('/', '\\')) for w, _, fs in sorted(os.walk(p)) for x in sorted(fs)]; trees += [x for x in t if len(x[1]) < 56]
            for x in t:
                if len(x[1]) >= 56: print('NOT COPIED (the agent takes 55 characters): ' + x[1])
        elif o == '-t': tmo = int(a.pop(0))
        elif o == '-s': pics.append((None, a.pop(0)))
        elif o == '-S': pics.append((float(a.pop(0)), a.pop(0)))
        elif o == '-w': show = 1
        elif o == '-k': keep = True
        elif o == '-K': keys = a.pop(0)
    D = d(n)
    if not more:
        if not os.path.exists(D + '/backing') or open(D + '/backing').read() != stamp(n): sys.exit('REFUSED: the disk under %s has changed since its base was made (vx.py base %s)' % (n, n))
        kill(n); r = rd(n) + '/run.qcow2'
        over(r, D + '/base.qcow2', 'qcow2')
        if cfg(n).get('d'): over(rd(n) + '/rund.qcow2', D + '/based.qcow2', 'qcow2')
        f = open(D + '/job.raw', 'r+b'); f.write(b'RJOB' + struct.pack('<I', int(open(D + '/seq0').read()))); f.seek(8192); f.write(bytes(512)); f.close()      # (the number the saved agent knows: else it does the last job of the run before once more)
        start(n, r, ['-incoming', 'exec:gzip -dc %s/state.gz' % D]); t = time.time()
        while time.time() - t < 240:                                        # the state was saved from a stopped machine: it has to be started when it is all there
            st = qmp(n, 'hmp', 'info status')
            if 'running' in st: break
            if 'status' in st and 'inmigrate' not in st: qmp(n, 'hmp', 'cont')
            time.sleep(0.3)
        else: sys.exit('the machine does not run: %s' % st)
    while trees:                                                         # in portions of at most 100 files or 28 MB
        k = z = 0
        while k < len(trees) and k < 100 and (not k or z + os.path.getsize(trees[k][0]) < 28 << 20): z += os.path.getsize(trees[k][0]) + 511; k += 1
        c, o = result(n, post(n, 'cmd /c ver', ['%s=%s' % x for x in trees[:k]]), 200); trees = trees[k:]
        if c != 0: print('the files did not arrive', o); break
    for j in joins: print(result(n, post(n, j, wait=100), 120)[1].decode('latin1').strip())
    s = post(n, ' '.join(a).replace('REX64W ', 'C:\\REXAPPS\\REX\\REX64\\REX64W ').replace('REX64 ', 'C:\\REXAPPS\\REX\\REX64\\REX64 '), files, show, tmo); t = time.time()
    for at, p in [x for x in pics if x[0] is not None]:
        while time.time() - t < at: time.sleep(0.2)
        if keys: qmp(n, *keys.split()); keys = None
        qmp(n, 'shot', p)
    c, o = result(n, s, tmo + 25)
    if c is None: print('machine:', qmp(n, 'hmp', 'info status').strip())
    sys.stdout.write(o.decode('latin1').replace('\r\n', '\n')); print('[exit code %s, %.1f s]' % ('%x' % c if c is not None else None, time.time() - t))
    for at, p in pics:
        if at is None: qmp(n, 'shot', p)
    if not keep: kill(n)
    if not keep: drop(n)
    return c
def main():
    c, a = sys.argv[1], sys.argv[2:]
    if c == 'base': base(a[0])
    elif c == 'run': sys.exit(0 if run(a[0], a[1:]) == 0 else 1)
    elif c == 'more': sys.exit(0 if run(a[0], a[1:], True) == 0 else 1)
    elif c == 'q': print(qmp(a[0], *a[1:]))
    elif c == 'keep': fin(a[0], stamp(a[0]), time.time())
    elif c == 'kill': kill(a[0])
main()
