#!/usr/bin/env python3
"""vm.py - one NT test VM per directory, driven by what its screen shows

    VM=/home/claude/vm/NAME  REPO=/home/claude/wt/NAME  vm.py COMMAND ...

  boot [gdb] [deploy] [cd=FILE.iso] [net] [snd] [vga=cirrus]   start, log on, wait for Program Manager
  deploy              (VM off) copy REPO/bin/x86 + runtime into C:\\REXAPPS\\REX
  up                  (VM on)  the same REX binaries through floppy A: and a batch in the guest - no reboot
  off                 shut the guest down cleanly and stop qemu
  fl FILE...          (VM on)  these files on a new floppy in A: ; flget NAME: a file from it
  task CMDLINE        (VM on)  start from the Task List (Program Manager may be covered)
  run CMDLINE         Program Manager, File, Run
  rex CMDLINE         the same, started through REXLDR
  shot FILE.png       screenshot
  settle SECS [MAX]   wait until the screen has not changed for SECS (at most MAX, default 300)
  change [MAX]        wait until the screen differs from now (at most MAX, default 300), then settle 3
  q ...               pass the rest to qmp.py (key/type/rclick/rdclick/rdrag/wait/shot/hmp)
  put SRC... DST      (VM off only) host files or folders -> C:/dir or D:/dir   (8.3 names; made if missing)
  tree SRC DST        (VM off only) a host folder with long names -> guest folder (8.3 + _REXLFN.TXT)
  get PATH [OUT]      read a guest file (C:/x or D:/x); also while the VM runs (what is on disk so far)
  ls PATH             list a guest folder
  rm PATH / rmdir PATH  (VM off only)
  state               running or not, screen size
"""
import os, re, shutil, subprocess, sys, tempfile, time
SR = '/home/claude/sr'
VM = os.environ.get('VM', '/home/claude/vm/C').rstrip('/')
REPO = os.environ.get('REPO', '/home/claude/RetroExtender').rstrip('/')
REF = os.environ.get('REFDIR', SR + '/ref')
SOCK = VM + '/q.sock'
AIO = ',aio=' + os.environ.get('AIO', 'io_uring')        # the disk without worker threads: a sector takes a tenth of the time (found by `office`; AIO=threads: as before)
OFF = '@@%d' % (63 * 512)
def disk(p):
    d, rest = p[0].upper(), p[2:].replace('\\', '/')
    img = {'C': VM + '/' + os.environ.get('CDISK', 'w31.raw'), 'D': VM + '/' + os.environ.get('DDISK', 'd351.raw'), 'E': VM + '/e351.raw'}[d]
    return img + OFF, '::' + (rest if rest.startswith('/') else '/' + rest)
def running():
    r = subprocess.run(['pgrep', '-f', 'qemu-system.*file=%s/' % re.escape(VM)], capture_output=True, text=True)
    return r.stdout.split()
def need_off():
    if running(): sys.exit('REFUSED: the VM %s is running - never write to its disks now (vm.py off first)' % VM)
def qmp(*a, **k):
    return subprocess.run(['python3', SR + '/qmp.py', SOCK] + [str(x) for x in a], capture_output=True, text=True, timeout=k.get('timeout', 900))
def grab():
    from PIL import Image
    f = tempfile.mktemp(suffix='.png', dir='/tmp'); qmp('shot', f)
    try: im = Image.open(f).convert('RGB'); im.load()
    except Exception: return None
    finally:
        try: os.unlink(f)
        except OSError: pass
    return im
def diff(a, b):
    """share of differing pixels"""
    from PIL import ImageChops
    if a is None or b is None or a.size != b.size: return 1.0
    h = ImageChops.difference(a, b).convert('L').point(lambda v: 255 if v > 24 else 0).histogram()
    return h[255] / float(a.size[0] * a.size[1])
def like(ref, box, mx, tol=0.02, every=2):
    from PIL import Image
    r = Image.open(os.path.join(REF, ref)).convert('RGB'); t0 = time.time()
    if box: r = r.crop(box)
    while time.time() - t0 < mx:
        im = grab()
        if im is not None and (im.crop(box) if box else im).size == r.size and diff(im.crop(box) if box else im, r) < tol: return time.time() - t0
        time.sleep(every)
    return None
def settle(n, mx=300):
    last = grab(); t0 = t = time.time()
    while time.time() - t0 < mx:
        time.sleep(1); im = grab()
        if diff(im, last) > 0.0004: last = im; t = time.time()
        elif time.time() - t >= n: return True
    return False
def change(mx=300):
    a = grab(); t0 = time.time()
    while time.time() - t0 < mx:
        time.sleep(1)
        if diff(grab(), a) > 0.002: settle(3, 60); return True
    return False
def shutdown():
    if not running(): return
    qmp('key', 'ctrl-alt-delete', 'wait', 5, 'key', 'alt-s', 'wait', 3, 'key', 'ret')
    im = grab()
    if im is not None and im.size[0] > 720:                    # WINVBE: no picture to compare with; the last screen stands still
        time.sleep(10); settle(8, 80); ok = 1
    else: ok = like('off31.png', None, 90, 0.05) if os.path.exists(REF + '/off31.png') else (time.sleep(20) or 1)
    qmp('shot', VM + '/off.png', 'quit'); t0 = time.time()
    while running() and time.time() - t0 < 15: time.sleep(0.5)
    print('off' if not running() else 'STILL RUNNING', '' if ok else '(the "safe to turn off" screen was not seen)')
def deploy():
    need_off(); os.environ['TZ'] = 'Europe/Istanbul'
    img, _ = disk('C:/'); b = REPO + '/bin/x86'; m = lambda s, d: subprocess.run(['mcopy', '-o', '-i', img, s, '::/REXAPPS/REX/' + d], check=True)
    for f in ('REXCORE.dll', 'REXSHIM.dll', 'REXLDR.exe', 'REXLDR.com', 'REXUNI.dll', 'REXK.SYS', 'REXRUND.exe', 'REXDX.dll', 'REXWRT.dll', 'REXNONE.exe'):
        if os.path.exists(b + '/' + f): m(b + '/' + f, f.upper())
    if os.path.exists(REPO + '/runtime/net/x86/REXNET.DLL'): m(REPO + '/runtime/net/x86/REXNET.DLL', 'REXNET.DLL')
    if os.path.exists(REPO + '/runtime/dwrite/x86/REXDW.DLL'): m(REPO + '/runtime/dwrite/x86/REXDW.DLL', 'REXDW.DLL')       # (an old one, prepared by an older REX, stayed otherwise)
    r = REPO + '/runtime/rosrt'
    n83 = {k: v.upper() for k, v in eval(re.search(r'ROSRT_83 = (\{.*?\})', open(REPO + '/tools/mkpkg.py').read(), re.S).group(1)).items()}
    for f in sorted(os.listdir(r)):
        if f.lower().endswith(('.dll', '.tlb')): m(r + '/' + f, 'ROSRT/' + n83.get(f.lower(), f.upper()))
    here = {n83.get(f.lower(), f.upper()) for f in os.listdir(r)}           # runtime DLLs REX no longer has
    for l in subprocess.run(['mdir', '-b', '-i', img, '::/REXAPPS/REX/ROSRT'], capture_output=True, text=True).stdout.split():
        g = l.split('/')[-1]
        if g.upper().endswith(('.DLL', '.PEM')) and g.upper() not in here: subprocess.run(['mdel', '-i', img, '::/REXAPPS/REX/ROSRT/' + g], capture_output=True); print('gone from ROSRT:', g)
    o = subprocess.run(['python3', REPO + '/tools/mkpkg.py', '--rosrt-ini', r], capture_output=True)
    if o.returncode == 0 and b'[copy]' in o.stdout:
        t = tempfile.NamedTemporaryFile(delete=False); t.write(o.stdout.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')); t.close(); m(t.name, 'ROSRT/ROSRT.INI'); os.unlink(t.name)
    if os.path.exists(REPO + '/runtime/fonts/MARLETT.TTF'): m(REPO + '/runtime/fonts/MARLETT.TTF', 'REXFONTS/MARLETT.TTF')
    subprocess.run(['mmd', '-i', img, '-D', 's', '::/REXAPPS/REX/MSI'], capture_output=True)
    m(r + '/msiexec.exe', 'MSI/MSIEXEC.EXE')
    t = tempfile.mkdtemp(); subprocess.run(['python3', REPO + '/tools/mkapps.py', t + '/APPS'], check=True, capture_output=True)
    subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', img, t + '/APPS', '::/REXAPPS/REX/'], check=True); shutil.rmtree(t)
    print('deployed', REPO)
def boot(a):
    if running(): shutdown()
    if running(): sys.exit('the VM does not stop')
    if 'deploy' in a: deploy()
    try: os.unlink(SOCK)
    except OSError: pass
    fl = VM + '/flop.img'
    if not os.path.exists(fl): subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True)
    vga = ([x[4:] for x in a if x.startswith('vga=')] or ['std'])[0]
    cmd = [os.environ.get('QEMU', '/opt/qemu-fpu/run.sh'), '-M', 'pc', '-accel', 'tcg,tb-size=' + os.environ.get('TBSIZE', '96'), '-m', os.environ.get('MEM', '256'), '-cpu', os.environ.get('CPU', 'coreduo'), '-smp', '1', '-vga', vga,
           '-display', 'none', '-rtc', 'base=localtime', *(['-icount', os.environ['ICOUNT']] if os.environ.get('ICOUNT') else []), '-boot', 'c', '-qmp', 'unix:%s,server,nowait' % SOCK,
           '-drive', 'file=%s,format=raw,cache=unsafe%s,if=ide,index=0' % (VM + '/' + os.environ.get('CDISK', 'w31.raw'), AIO),
           '-drive', 'file=%s/%s,format=raw,cache=unsafe%s,if=ide,index=1' % (VM, os.environ.get('DDISK', 'd351.raw'), AIO), '-drive', 'file=%s,format=raw,if=floppy,index=0' % fl]
    if os.path.exists(VM + '/e351.raw') and 'DDISK' not in os.environ: cmd += ['-drive', 'file=%s/e351.raw,format=raw,cache=unsafe%s,if=ide,index=%s' % (VM, AIO, 3 if any(x.startswith("cd=") for x in a) else 2)]      # a second data disk (IDEs)
    if 'gdb' in a: cmd += ['-gdb', 'unix:%s/gdb.sock,server,nowait' % VM]
    if 'net' not in a: cmd += ['-nic', 'none']
    for x in a:
        if x.startswith('cd='): cmd += ['-drive', 'file=%s,format=raw,if=ide,index=2,media=cdrom,readonly=on' % x[3:]]
    cmd += os.environ.get('EXTRA', '').split()
    subprocess.Popen(cmd, stdout=open(VM + '/qemu.log', 'w'), stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
    t0 = time.time()
    while not os.path.exists(SOCK) and time.time() - t0 < 20: time.sleep(0.3)
    if 'nologon' in a: return
    t = like('logon31.png', (150, 150, 490, 330), 400, 0.03)
    if t is None: qmp('shot', VM + '/boot.png'); sys.exit('no logon screen after 400 s - see %s/boot.png' % VM)
    qmp('key', 'ctrl-alt-delete', 'wait', 4, 'type', 'rex', 'wait', 1, 'key', 'ret')
    t2 = like('desk31.png', (330, 245, 640, 262), 60, 0.12); settle(4, 60)
    if t2 is None: qmp('shot', VM + '/boot.png')
    print('booted: logon screen %.0f s, desktop %s' % (t, 'after %.0f s more' % t2 if t2 is not None else 'NOT SEEN - look at a screenshot'))
def progman():
    """Program Manager to the front (its title bar stays at 450,253 in the test image)"""
    qmp('rclick', 470, 253, 'wait', 1)
def run(cl, wait=True):
    progman(); qmp('key', 'alt-f', 'wait', 1, 'key', 'r', 'wait', 2, 'type', cl, 'wait', 1, 'key', 'ret')
def up(which=()):
    """REX binaries to a running guest through the floppy drive, compressed (mscompress; NT's EXPAND unpacks them)"""
    os.environ['TZ'] = 'Europe/Istanbul'; b = REPO + '/bin/x86'; t = tempfile.mkdtemp(); sets = []; fs = []
    for f in which or ('REXCORE.dll', 'REXSHIM.dll', 'REXLDR.exe', 'REXLDR.com', 'REXRUND.exe'):
        shutil.copy(b + '/' + f, t + '/' + f.upper()); subprocess.run(['mscompress', t + '/' + f.upper()], check=True, capture_output=True)
        fs.append((os.path.getsize(t + '/' + f.upper() + '_'), f.upper()))
    big = [(n, f) for n, f in fs if n > 1450000]
    for n, f in big: sets += [[1450000, ['part1' + f]], [n - 1400000 + 512, ['part2' + f]]]
    for n, f in sorted((x for x in fs if x not in big), reverse=True):
        for q in sets:
            if q[0] + n + 512 <= 1450000: q[0] += n + 512; q[1].append(f); break
        else: sets.append([n + 512, [f]])
    ok = VM + '/.upn'; num = (int(open(ok).read()) if os.path.exists(ok) else 0) + 1; open(ok, 'w').write(str(num))
    for k, (n, q) in enumerate(sets):
        fl = VM + '/flop%d.img' % ((int(time.time()) + k) % 2)
        subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True)
        lines = []
        for f in q:
            if f.startswith('part'):                                    # a file larger than a floppy: in two halves
                h, g = int(f[4]), f[5:]; d = open(t + '/' + g + '_', 'rb').read(); m2 = 1400000; open(t + '/HALF%d' % h, 'wb').write(d[:m2] if h == 1 else d[m2:])
                subprocess.run(['mcopy', '-o', '-i', fl, t + '/HALF%d' % h, '::/HALF%d' % h], check=True)
                lines += ['copy /b A:\\HALF1 C:\\HALF1'] if h == 1 else ['copy /b C:\\HALF1+A:\\HALF2 C:\\HALF.DL_', 'expand C:\\HALF.DL_ C:\\REXAPPS\\REX\\' + g, 'del C:\\HALF1', 'del C:\\HALF.DL_']
            else:
                subprocess.run(['mcopy', '-o', '-i', fl, t + '/' + f + '_', '::/' + f[:-1] + '_'], check=True); lines.append('expand A:\\%s_ C:\\REXAPPS\\REX\\%s' % (f[:-1], f))
        bat = t + '/UP.BAT'; open(bat, 'w', newline='').write(''.join(x + '\r\n' for x in lines) + 'echo ok%d > C:\\UPOK%d.TXT\r\nexit\r\n' % (num, k))
        subprocess.run(['mcopy', '-o', '-i', fl, bat, '::/UP.BAT'], check=True)
        r = qmp('hmp', 'change floppy0 %s raw' % fl); print((r.stdout + r.stderr).strip()[-200:])
        run('A:\\UP.BAT'); t0 = time.time(); img, d = disk('C:/UPOK%d.TXT' % k)
        while time.time() - t0 < 240:
            time.sleep(4)
            if ('ok%d ' % num) in subprocess.run(['mtype', '-i', img, d], capture_output=True, text=True).stdout: break
        else: shutil.rmtree(t); sys.exit('up: the guest did not report the end of A:\\UP.BAT - look at a screenshot')
    shutil.rmtree(t); time.sleep(3); print('updated:', ' '.join(f for n, f in fs))
def unpause():
    """a debugger that was killed at a breakpoint leaves the guest stopped: go on (not while one is attached)"""
    if not running() or subprocess.run(['pgrep', '-f', 'gdb .*ntg.py'], capture_output=True).stdout and gdb_on(): return
    if 'paused' in qmp('hmp', 'info status').stdout:
        # a new connection makes qemu forget the breakpoints of the killed one (they would stop the guest again and again)
        if os.path.exists(VM + '/gdb.sock'):
            subprocess.run(['timeout', '20', 'gdb', '-q', '-batch', '-ex', 'set architecture i386', '-ex', 'target remote %s/gdb.sock' % VM, '-ex', 'detach'], capture_output=True)
        qmp('hmp', 'cont')
def gdb_on():
    """is a gdb connected to this VM? (its environment names the VM)"""
    for p in subprocess.run(['pgrep', '-f', 'gdb .*ntg.py'], capture_output=True, text=True).stdout.split():
        try: e = open('/proc/%s/environ' % p, 'rb').read().split(b'\0')
        except OSError: continue
        if ('VM=' + VM).encode() in e: return True
    return False
def main():
    a = sys.argv[1:]
    if not a: print(__doc__); return
    c, a = a[0], a[1:]
    if c in ('run', 'rex', 'task', 'shot', 'settle', 'change', 'q', 'off', 'up'): unpause()
    if c == 'boot': boot(a)
    elif c == 'deploy': deploy()
    elif c == 'up': up(a)
    elif c == 'off': shutdown()
    elif c == 'run': run(' '.join(a))
    elif c == 'rex': run('C:\\REXAPPS\\REX\\REXLDR.EXE ' + ' '.join(a))
    elif c == 'shot': print(qmp('shot', os.path.abspath(a[0])).stdout.strip())
    elif c == 'settle': print('settled' if settle(float(a[0]), float(a[1]) if len(a) > 1 else 300) else 'still changing')
    elif c == 'change': print('changed' if change(float(a[0]) if a else 300) else 'no change')
    elif c == 'q': r = qmp(*a); print((r.stdout + r.stderr).strip())
    elif c == 'task':      # run a command from the Task List (Program Manager may be covered)
        qmp('key', 'ctrl-esc', 'wait', 2, 'key', 'alt-n', 'wait', 1, 'type', ' '.join(a), 'wait', 1, 'key', 'alt-r')
    elif c == 'fl':        # files -> a new floppy in A: of the running guest
        fl = VM + '/flop%d.img' % (int(time.time()) % 2); subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True)
        for f in a: subprocess.run(['mcopy', '-o', '-i', fl, f, '::/' + os.path.basename(f).upper()], check=True)
        r = qmp('hmp', 'change floppy0 %s raw' % fl); print((r.stdout + r.stderr).strip()[-200:])
    elif c == 'flget':     # a file from the floppy image now in the drive
        import glob
        fl = max(glob.glob(VM + '/flop*.img'), key=os.path.getmtime); o = subprocess.run(['mtype', '-i', fl, '::/' + a[0]], capture_output=True); sys.stdout.buffer.write(o.stdout); sys.stderr.buffer.write(o.stderr)
    elif c == 'state': print('running' if running() else 'off')
    elif c == 'put':
        need_off(); img, d = disk(a[-1])
        # one file and a destination that ends in a file name: that name, not a folder of it
        b = d.rsplit('/', 1)[-1]
        if len(a) == 2 and os.path.isfile(a[0]) and not a[-1].endswith(('/', '\\')) and '.' in b:
            par = d[:-len(b)].rstrip('/') or '/'
            if par not in ('::', '/'): subprocess.run(['mmd', '-i', img, '-D', 's', par], capture_output=True)
            subprocess.run(['mcopy', '-o', '-i', img, a[0], d], check=True); return
        subprocess.run(['mmd', '-i', img, '-D', 's', d], capture_output=True)
        for s in a[:-1]: subprocess.run(['mcopy', '-s', '-o', '-i', img, s, d.rstrip('/') + '/'], check=True)
    elif c == 'tree':
        need_off(); t = tempfile.mkdtemp(); subprocess.run(['python3', '/tmp/games/n/fatlfn.py', a[0], t + '/x'], check=True)
        img, d = disk(a[1]); subprocess.run(['mmd', '-i', img, '-D', 's', d], capture_output=True)
        for f in sorted(os.listdir(t + '/x')): subprocess.run(['mcopy', '-s', '-o', '-i', img, t + '/x/' + f, d.rstrip('/') + '/'], check=True)
        shutil.rmtree(t)
    elif c == 'get':
        img, d = disk(a[0]); o = subprocess.run(['mtype', '-i', img, d], capture_output=True)
        if len(a) > 1: open(a[1], 'wb').write(o.stdout)
        else: sys.stdout.buffer.write(o.stdout)
        if o.returncode: sys.exit(o.stderr.decode('latin1'))
    elif c == 'ls': img, d = disk(a[0]); subprocess.run(['mdir', '-i', img, d])
    elif c == 'rm': need_off(); img, d = disk(a[0]); subprocess.run(['mdel', '-i', img, d])
    elif c == 'rmdir': need_off(); img, d = disk(a[0]); subprocess.run(['mdeltree', '-i', img, d])
    else: sys.exit('unknown command ' + c + '\n' + __doc__)
main()
