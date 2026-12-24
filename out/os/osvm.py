#!/usr/bin/env python3
"""osvm.py - the test VMs of worker `os` (every system beside NT 3.1), driven by what the screen shows

    SYS=w95 (default)  VM=/home/claude/vm/os  REPO=/home/claude/wt/os  osvm.py COMMAND ...

  boot [gdb] [deploy] [cd=FILE.iso] [net] [snd] [vga=std|cirrus] [nowait]    start, wait for the desktop
  deploy              (VM off) renew REX in C:\\REXAPPS\\REX from REPO (bin/x86 + runtime)
  off                 shut the guest down cleanly and stop qemu ; kill = stop qemu at once (guest hangs)
  run CMDLINE         Start menu, Run...            rex CMDLINE = the same through REXLDR
  shot FILE.png       screenshot
  settle SECS [MAX]   wait until the screen has not changed for SECS
  change [MAX]        wait until the screen differs from now, then settle 3
  q ...               pass the rest to qmp.py (key/type/rclick/rdclick/rdrag/wait/shot/hmp)
  put SRC... DST      (VM off) host files or folders -> C:/dir ; tree SRC DST = the contents of a folder
  get PATH [OUT]      read a guest file (also while the VM runs: what is on disk so far) ; ls PATH
  rm PATH / rmdir PATH / mkdir PATH  (VM off)
  fl FILE...          (VM on) these files on a new floppy in A: ; flget NAME = a file from it
  cd DIR|FILE.iso     (VM on) this folder (or image) as the CD in the CD drive ; cd none = eject
  up [FILE...]        (VM on) new REX binaries through the CD drive
  fldir               list the floppy
  state               running or not
"""
import os, re, shutil, subprocess, sys, tempfile, time, glob
SR = '/home/claude/sr'
VM = os.environ.get('VM', '/home/claude/vm/os').rstrip('/')
REPO = os.environ.get('REPO', '/home/claude/wt/os').rstrip('/')
OUT = '/home/claude/out/os'
SYS = os.environ.get('SYS', open(VM + '/SYS').read().strip() if os.path.exists(VM + '/SYS') else 'w95')
# per system: disk image, partition start, memory, cpu, how the Start menu is opened, how it is shut down
T = {
 'w95': dict(disk='w95.raw', fmt='raw', off=63 * 512, mem=256, cpu='coreduo', kind='9x', start=['ctrl-esc'], run='r', off_keys=['ctrl-esc', '@1.5', 'u', '@2', 'ret']),
 'w98': dict(disk='w98.raw', fmt='raw', off=63 * 512, mem=256, cpu='coreduo', kind='9x', start=['ctrl-esc'], run='r', off_keys=['ctrl-esc', '@1.5', 'u', '@2', 'ret']),
}
C = T[SYS]
SOCK = VM + '/q.sock'
IMG = VM + '/' + os.environ.get('CDISK', C['disk'])
PART = IMG + '@@%d' % C['off']
def gp(p):
    d, rest = p[0].upper(), p[2:].replace('\\', '/')
    if d != 'C': sys.exit('only C: (%s)' % p)
    return '::' + (rest if rest.startswith('/') else '/' + rest)
def running():
    r = subprocess.run(['pgrep', '-f', 'qemu-system.*file=%s/' % re.escape(VM)], capture_output=True, text=True)
    return r.stdout.split()
def need_off():
    if running(): sys.exit('REFUSED: the VM %s is running - never write to its disk now (osvm.py off first)' % VM)
def qmp(*a, **k):
    return subprocess.run(['python3', os.environ.get('QMPY', SR + '/qmp.py'), SOCK] + [str(x) for x in a], capture_output=True, text=True, timeout=k.get('timeout', 900))
def grab():
    from PIL import Image
    f = tempfile.mktemp(suffix='.png', dir='/tmp/os'); qmp('shot', f)
    try: im = Image.open(f).convert('RGB'); im.load()
    except Exception: return None
    finally:
        try: os.unlink(f)
        except OSError: pass
    return im
def diff(a, b):
    from PIL import ImageChops
    if a is None or b is None or a.size != b.size: return 1.0
    h = ImageChops.difference(a, b).convert('L').point(lambda v: 255 if v > 24 else 0).histogram()
    return h[255] / float(a.size[0] * a.size[1])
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
def taskbar(im):
    """a task bar at the bottom: its rows are the button face for the most part"""
    if im is None or im.size[1] < 480: return False
    w, h = im.size; b = im.crop((0, h - 22, w, h - 4)); n = 0
    for c, v in b.getcolors(1 << 20) or []: 
        pass
    cs = sorted(b.getcolors(1 << 20) or [], reverse=True)
    return bool(cs) and cs[0][0] > 0.45 * b.size[0] * b.size[1] and min(cs[0][1]) > 180 and max(cs[0][1]) < 245
def desktop(mx):
    t0 = time.time()
    while time.time() - t0 < mx:
        if taskbar(grab()): return time.time() - t0
        time.sleep(2)
    return None
def keys(l):
    a = []
    for k in l:
        a += ['wait', k[1:]] if k[0] == '@' else ['key', k]
    qmp(*a)
def shutdown():
    if not running(): print('off already'); return
    keys(C['off_keys']); t0 = time.time(); seen = 0; ends = [25, 45, 65, 85, 105]
    while running() and time.time() - t0 < 160:
        time.sleep(2); im = grab()
        if ends and time.time() - t0 > ends[0] and not seen: ends.pop(0); keys(['alt-e'])     # "not responding": End Task
        if im is None: continue
        if im.size[1] in (400, 200) or (im.size[0] == 320): seen += 1
        if seen > 2: break
    qmp('shot', VM + '/off.png'); qmp('quit'); t1 = time.time()
    while running() and time.time() - t1 < 15: time.sleep(0.5)
    print('off' if not running() else 'STILL RUNNING', '' if seen > 2 or time.time() - t0 < 160 else '(the "safe to turn off" screen was not seen, see off.png)')
def mc(s, d): subprocess.run(['mcopy', '-o', '-i', PART, s, d], check=True)
def exists(d): return subprocess.run(['mdir', '-i', PART, d], capture_output=True).returncode == 0
def deploy():
    """renew the files of an installed REX (REXSETUP made the folder); a first deploy makes the folders"""
    need_off(); os.environ['TZ'] = 'Europe/Istanbul'; b = REPO + '/bin/x86'; R = '::/REXAPPS/REX/'
    for d in ('::/REXAPPS', '::/REXAPPS/REX', R + 'ROSRT', R + 'REXFONTS', R + 'MSI'): subprocess.run(['mmd', '-i', PART, '-D', 's', d], capture_output=True)
    for f in ('REXCORE.dll', 'REXSHIM.dll', 'REXLDR.exe', 'REXLDR.com', 'REXUNI.dll', 'REXK.SYS', 'REXRUND.exe', 'REXDX.dll', 'REXNONE.exe', 'REXCFG.exe', 'REXPATCH.exe'):
        if os.path.exists(b + '/' + f): mc(b + '/' + f, R + f.upper())
    for f, g in (('net/x86/REXNET.DLL', 'REXNET.DLL'), ('dwrite/x86/REXDW.DLL', 'REXDW.DLL')):
        if os.path.exists(REPO + '/runtime/' + f): mc(REPO + '/runtime/' + f, R + g)
    r = REPO + '/runtime/rosrt'; n83 = {'windowscodecs.dll': 'WINCODEC.DLL'}
    for f in sorted(os.listdir(r)):
        if f.lower().endswith(('.dll', '.tlb')): mc(r + '/' + f, R + 'ROSRT/' + n83.get(f.lower(), f.upper()))
    here = {n83.get(f.lower(), f.upper()) for f in os.listdir(r)}
    for l in subprocess.run(['mdir', '-b', '-i', PART, R + 'ROSRT'], capture_output=True, text=True).stdout.split():
        g = l.split('/')[-1]
        if g.upper().endswith(('.DLL', '.PEM')) and g.upper() not in here: subprocess.run(['mdel', '-i', PART, R + 'ROSRT/' + g], capture_output=True); print('gone from ROSRT:', g)
    o = subprocess.run(['python3', REPO + '/tools/mkpkg.py', '--rosrt-ini', r], capture_output=True)
    if o.returncode == 0 and b'[copy]' in o.stdout:
        t = tempfile.NamedTemporaryFile(delete=False); t.write(o.stdout.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')); t.close(); mc(t.name, R + 'ROSRT/ROSRT.INI'); os.unlink(t.name)
    for f in sorted(os.listdir(REPO + '/runtime/fonts')):
        if f.lower().endswith('.ttf') and (f == 'MARLETT.TTF' or not exists(R + 'REXFONTS/' + f)): mc(REPO + '/runtime/fonts/' + f, R + 'REXFONTS/' + f.upper())
    mc(r + '/msiexec.exe', R + 'MSI/MSIEXEC.EXE')
    t = tempfile.mkdtemp(dir='/tmp/os'); subprocess.run(['python3', REPO + '/tools/mkapps.py', t + '/APPS'], check=True, capture_output=True)
    subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', PART, t + '/APPS', R], check=True); shutil.rmtree(t)
    print('deployed', REPO)
def mkiso(src, iso):
    subprocess.run(['genisoimage', '-quiet', '-J', '-joliet-long', '-l', '-r', '-V', 'REXTEST', '-o', iso, src], check=True)
def boot(a):
    if running(): shutdown()
    if running(): sys.exit('the VM does not stop')
    if 'deploy' in a: deploy()
    try: os.unlink(SOCK)
    except OSError: pass
    fl = VM + '/flop.img'
    subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True) if not os.path.exists(fl) else None
    vga = ([x[4:] for x in a if x.startswith('vga=')] or ['std'])[0]
    cmd = [os.environ.get('QEMU', '/opt/qemu-fpu/run.sh' if SYS != 'xp64' else '/opt/qemu-fpu/run64.sh'), '-M', 'pc', '-accel', 'tcg,tb-size=' + os.environ.get('TBSIZE', '160'), '-m', os.environ.get('MEM', str(C['mem'])), '-cpu', os.environ.get('CPU', C['cpu']), '-smp', '1', '-vga', vga,
           '-display', 'none', '-rtc', 'base=' + time.strftime('%Y-%m-%dT%H:%M:%S', time.localtime(time.time() + 86400 - 7200 * (time.localtime().tm_hour >= 22))), '-boot', 'c', '-qmp', 'unix:%s,server,nowait' % SOCK,
           '-drive', 'file=%s,format=%s,if=ide,index=0,cache=unsafe,aio=%s' % (IMG, C['fmt'], os.environ.get('AIO', 'threads')), '-drive', 'file=%s,format=raw,if=floppy,index=0' % fl]
    cd = [x[3:] for x in a if x.startswith('cd=')]
    # aio=io_uring completes so fast that Windows 95's IDE driver misses an interrupt now and then (measured 22 Dec 18:08: the
    # kernel waits for a page for ever, drive idle with status 50h, no interrupt pending): threads here
    # no CD drive unless asked for (cd or cd=ISO): beside the hard disk on one channel it makes Windows 95's IDE driver
    # return from an interrupt with a wrong stack now and then (measured 22 Dec 16:05: a dead guest, "protection error")
    if cd or 'cd' in a: cmd += ['-drive', 'id=cd,if=ide,index=%d,media=cdrom,readonly=on' % C.get('cdindex', 1) + (',file=%s,format=raw' % cd[0] if cd else '')]
    if 'gdb' in a: cmd += ['-gdb', 'unix:%s/gdb.sock,server,nowait' % VM]
    if 'net' not in a: cmd += ['-nic', 'none']
    cmd += os.environ.get('EXTRA', '').split()
    subprocess.Popen(cmd, stdout=open(VM + '/qemu.log', 'w'), stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
    t0 = time.time()
    while not os.path.exists(SOCK) and time.time() - t0 < 20: time.sleep(0.3)
    if 'nowait' in a: return
    t = desktop(int(os.environ.get('BOOTMAX', '300')))
    if t is None: qmp('shot', VM + '/boot.png'); sys.exit('no desktop - see %s/boot.png' % VM)
    settle(5, 90); print('booted: desktop after %.0f s, settled %.0f s' % (t, time.time() - t0))
def wait_diff(ref, mx, tol=0.004):
    t0 = time.time()
    while time.time() - t0 < mx:
        time.sleep(0.4); im = grab()
        if diff(im, ref) > tol: return im
    return None
def run(cl):
    """Start menu, Run...: each step is looked at (a slow guest loses keys otherwise)"""
    for n in range(4):
        a = grab(); keys(C['start']); b = wait_diff(a, 8)
        if b is None: keys(['esc', '@1']); continue
        time.sleep(0.8); b = grab(); keys([C['run']]); c = wait_diff(b, 8)
        if c is not None:
            time.sleep(1.2)
            # an old command may stand there marked: typing replaces it
            qmp('type', cl, 'wait', 0.8, 'key', 'ret'); return
        keys(['esc', '@1'])
    print('the Run dialog did not open')
def cdin(iso):
    if os.path.isdir(iso): d, iso = iso, VM + '/cd%d.iso' % (int(time.time()) % 2); mkiso(d, iso)
    r = qmp('hmp', 'change cd %s raw' % iso); print((r.stdout + r.stderr).strip()[-200:], end='')
def up(which=()):
    """the REX binaries to a running guest through the CD drive (D:)"""
    t = VM + '/upcd'; shutil.rmtree(t, ignore_errors=True); os.makedirs(t); os.environ['TZ'] = 'Europe/Istanbul'
    for f in which or ('REXCORE.dll', 'REXSHIM.dll', 'REXLDR.exe', 'REXUNI.dll', 'REXRUND.exe', 'REXSETUP.exe', 'REXUNINS.exe', 'REXCFG.exe'):
        g = f if '/' in f else REPO + '/bin/x86/' + f
        shutil.copy(g, t + '/' + os.path.basename(f).upper())
        os.utime(t + '/' + os.path.basename(f).upper())
    open(t + '/UP.BAT', 'w', newline='').write('@echo off\r\nattrib -r C:\\REXAPPS\\REX\\*.*\r\ncopy D:\\REX*.* C:\\REXAPPS\\REX\r\ncopy D:\\*.BAT C:\\\r\ncopy D:\\DBGRUN.EXE C:\\\r\nattrib -r C:\\REXAPPS\\REX\\*.*\r\necho ok > C:\\UPOK.TXT\r\nexit\r\n')
    for f in glob.glob('/tmp/os/tcd/*'): shutil.copy(f, t)
    cdin(t); time.sleep(2); run('command /c D:\\UP.BAT'); time.sleep(6); settle(3, 90); print('copied')
def main():
    a = sys.argv[1:]
    if not a: print(__doc__); return
    c, a = a[0], a[1:]
    if c == 'boot': boot(a)
    elif c == 'deploy': deploy()
    elif c == 'off': shutdown()
    elif c == 'kill': qmp('quit'); time.sleep(2); print('off' if not running() else 'STILL RUNNING')
    elif c == 'run': run(' '.join(a))
    elif c == 'up': up(a)
    elif c == 'rex': run('C:\\REXAPPS\\REX\\REXLDR.EXE ' + ' '.join(a))
    elif c == 'shot': print(qmp('shot', os.path.abspath(a[0])).stdout.strip())
    elif c == 'settle': print('settled' if settle(float(a[0]), float(a[1]) if len(a) > 1 else 300) else 'still changing')
    elif c == 'change': print('changed' if change(float(a[0]) if a else 300) else 'no change')
    elif c == 'q': r = qmp(*a); print((r.stdout + r.stderr).strip())
    elif c == 'fl':
        fl = VM + '/flop%d.img' % (int(time.time()) % 2); subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True)
        for f in a: subprocess.run(['mcopy', '-o', '-i', fl, f, '::/' + os.path.basename(f).upper()], check=True)
        r = qmp('hmp', 'change floppy0 %s raw' % fl); print((r.stdout + r.stderr).strip()[-200:])
    elif c == 'flget':
        fl = max(glob.glob(VM + '/flop*.img'), key=os.path.getmtime); o = subprocess.run(['mtype', '-i', fl, '::/' + a[0]], capture_output=True); sys.stdout.buffer.write(o.stdout); sys.stderr.buffer.write(o.stderr)
    elif c == 'fldir': fl = max(glob.glob(VM + '/flop*.img'), key=os.path.getmtime); subprocess.run(['mdir', '-i', fl, '::/'])
    elif c == 'cd':
        if a[0] == 'none': print(qmp('hmp', 'eject -f cd').stdout.strip()); return
        cdin(os.path.abspath(a[0]))
    elif c == 'state': print('running' if running() else 'off')
    elif c == 'put':
        need_off(); d = gp(a[-1]); b = d.rsplit('/', 1)[-1]
        if len(a) == 2 and os.path.isfile(a[0]) and not a[-1].endswith(('/', '\\')) and '.' in b: mc(a[0], d); return
        p = '::'
        for x in d[2:].strip('/').split('/'):
            p += '/' + x; subprocess.run(['mmd', '-i', PART, '-D', 's', p], capture_output=True) if x else None
        for s in a[:-1]: subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', PART, s, d.rstrip('/') + '/'], check=True)
    elif c == 'tree':
        need_off(); d = gp(a[1]); p = '::'
        for x in d[2:].strip('/').split('/'): p += '/' + x; subprocess.run(['mmd', '-i', PART, '-D', 's', p], capture_output=True)
        for f in sorted(os.listdir(a[0])): subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', PART, a[0].rstrip('/') + '/' + f, d.rstrip('/') + '/'], check=True)
    elif c == 'get':
        o = subprocess.run(['mtype', '-i', PART, gp(a[0])], capture_output=True)
        if len(a) > 1: open(a[1], 'wb').write(o.stdout)
        else: sys.stdout.buffer.write(o.stdout)
        if o.returncode: sys.exit(o.stderr.decode('latin1'))
    elif c == 'ls': subprocess.run(['mdir', '-a', '-i', PART, gp(a[0])])
    elif c == 'rm': need_off(); subprocess.run(['mdel', '-i', PART, gp(a[0])])
    elif c == 'mkdir': need_off(); subprocess.run(['mmd', '-i', PART, gp(a[0])])
    elif c == 'rmdir': need_off(); subprocess.run(['mdeltree', '-i', PART, gp(a[0])])
    else: sys.exit('unknown command ' + c + '\n' + __doc__)
main()
