#!/usr/bin/env python3
"""ntvm.py - the test VMs of worker `nt` (NT 4.0, 2000, XP, NT 3.51, NT 3.5, XP x64), driven by what the screen shows

    SYS=nt4 (or the name in $VM/SYS)  VM=/home/claude/vm/nt  REPO=/home/claude/wt/nt  ntvm.py COMMAND ...
    Every system has its own folder $VM/<SYS>: its C: disk, d.raw = D: (one FAT16 volume of 2 GB: programs, results).

  boot [gdb] [deploy] [cd=FILE.iso] [net] [snd] [vga=std|cirrus] [nowait]    start, log on, wait for the desktop
  deploy              (VM off) renew REX in C:\\REXAPPS\\REX from REPO (bin/x86 + runtime)
  off                 shut the guest down cleanly and stop qemu ; kill = stop qemu at once (guest hangs)
  run CMDLINE         Start menu, Run...            rex CMDLINE = the same through REXLDR
  shot FILE.png       screenshot
  settle SECS [MAX]   wait until the screen has not changed for SECS
  ready SECS [MAX]    wait for the window of the program started last (a new button in the task bar) and SECS without a change
  change [MAX]        wait until the screen differs from now, then settle 3
  q ...               pass the rest to qmp.py (key/type/rclick/rdclick/rdrag/wait/shot/hmp)
  mkd [MB]            (VM off) a new, empty D: disk (FAT16, one volume)
  put SRC... DST      (VM off) host files or folders -> C:/dir or D:/dir ; tree SRC DST = the contents of a folder
  get PATH [OUT]      read a guest file (also while the VM runs: what is on disk so far) ; ls PATH
  rm PATH / rmdir PATH / mkdir PATH  (VM off)
  fl FILE...          (VM on) these files on a new floppy in A: ; flget NAME = a file from it
  cd DIR|FILE.iso     (VM on) this folder (or image) as the CD in the CD drive ; cd none = eject
  up [FILE...]        (VM on) new REX binaries through the CD drive
  state               running or not
"""
import os, re, shutil, subprocess, sys, tempfile, time, glob
SR = '/home/claude/sr'
BASE = os.environ.get('VM', '/home/claude/vm/nt').rstrip('/')
REPO = os.environ.get('REPO', '/home/claude/wt/nt').rstrip('/')
OUT = '/home/claude/out/nt'
TMP = '/tmp/nt'
SYS = os.environ.get('SYS') or (open(BASE + '/SYS').read().strip() if os.path.exists(BASE + '/SYS') else 'nt4')
# per system: disk image and its format, partition start (None = not FAT: no mtools), memory, cpu, how it is logged on, how Run is opened, how it is shut down
T = {
 'xp': dict(disk='xp.raw', fmt='raw', off=63 * 512, mem=320, cpu='pentium3', shell='explorer', cdletter='E', logon=None, pw='', start=['ctrl-esc'], run='r',
             off_keys=['ctrl-esc', '@2', 'u', '@4', 'u'], vga='std', winr='meta_l-r'),
 'w2k': dict(disk='w2k.raw', fmt='raw', off=63 * 512, mem=256, cpu='pentium3', shell='explorer', cdletter='E', logon=None, pw='', start=['ctrl-esc'], run='r',
             off_keys=['ctrl-esc', '@2', 'u', '@4', 'ret'], vga='cirrus', ahci=True),
 'nt4': dict(disk='nt4.raw', fmt='raw', off=63 * 512, mem=256, cpu='coreduo,level=2', shell='explorer', cdletter='E',
             logon=['ctrl-alt-delete', '@4', '#', '@1', 'ret'], pw='', start=['ctrl-esc'], run='r',
             off_keys=['ctrl-alt-delete', '@4', 'alt-s', '@3', 'ret']),
}
C = T[SYS]
VM = BASE + '/' + SYS
SOCK = VM + '/q.sock'
AIO = ',aio=' + os.environ.get('AIO', 'io_uring')
IMGC, IMGD = VM + '/' + C['disk'], VM + '/d.raw'
OFFD = 63 * 512
def disk(p):
    d, rest = p[0].upper(), p[2:].replace('\\', '/')
    rest = '::' + (rest if rest.startswith('/') else '/' + rest)
    if d == 'D': return IMGD + '@@%d' % OFFD, rest
    if d == 'C' and C['off'] is not None: return IMGC + '@@%d' % C['off'], rest
    sys.exit('no such volume here: %s' % p)
def running():
    r = subprocess.run(['pgrep', '-f', 'qemu-system.*file=%s/' % re.escape(VM)], capture_output=True, text=True)
    return r.stdout.split()
def need_off():
    if running(): sys.exit('REFUSED: the VM %s is running - never write to its disks now (ntvm.py off first)' % VM)
def qmp(*a, **k):
    return subprocess.run(['python3', SR + '/qmp.py', SOCK] + [str(x) for x in a], capture_output=True, text=True, timeout=k.get('timeout', 900))
def grab():
    from PIL import Image
    f = tempfile.mktemp(suffix='.png', dir=TMP); qmp('shot', f)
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
def button(im, ref):
    """a button more or less in the task bar than in REF (the preparing box of REXLDR has none)"""
    if im is None or ref is None or im.size != ref.size: return False
    w, h = im.size; b = (62, h - 24, w - 90, h - 4); return diff(im.crop(b), ref.crop(b)) > 0.01
def ready(n, mx=300):
    """a program's window is there (its button in the task bar) and nothing has changed for N seconds"""
    from PIL import Image
    ref = Image.open(VM + '/ref.png').convert('RGB'); last = grab(); t0 = t = time.time(); seen = 0
    while time.time() - t0 < mx:
        time.sleep(1); im = grab()
        if diff(im, last) > 0.0004: last = im; t = time.time()
        elif time.time() - t >= n and button(im, ref):
            seen += 1
            if seen > 1: return True
    return False
def taskbar(im):
    """a task bar at the bottom: its rows are the button face for the most part, and the desktop above is not"""
    if im is None or im.size[1] < 480: return False
    w, h = im.size; b = im.crop((0, h - 22, w, h - 4))
    if C.get('winr') and all(im.getpixel((x, h - 15))[2] > 180 and im.getpixel((x, h - 15))[0] < 90 for x in (150, 230, 310, 390, 470)) and im.getpixel((10, h - 10))[1] > 100 > im.getpixel((10, h - 10))[0]: return True      # XP's blue bar with the green button
    cs = sorted(b.getcolors(1 << 20) or [], reverse=True)
    return bool(cs) and cs[0][0] > 0.40 * b.size[0] * b.size[1] and min(cs[0][1]) > 180 and max(cs[0][1]) < 245
def keys(l):
    a = []
    for k in l:
        a += ['wait', k[1:]] if k[0] == '@' else ['type', C.get('pw', '')] if k == '#' else ['key', k]
    qmp(*a)
def dialog(im):
    """the logon box of NT ("Begin Logon"): grey in the middle, no task bar"""
    if im is None or im.size[1] < 480 or taskbar(im): return False
    w, h = im.size; b = im.crop((w // 2 - 170, h // 2 - 130, w // 2 + 170, h // 2 + 60))
    n = sum(c for c, v in b.getcolors(1 << 20) or [] if min(v) > 184 and max(v) < 232 and max(v) - min(v) < 14)
    return n > 0.25 * b.size[0] * b.size[1]
def shutdown():
    if not running(): print('off already'); return
    keys(C['off_keys']); t0 = time.time(); seen = 0
    while running() and time.time() - t0 < 420:
        time.sleep(2); im = grab()
        if im is None: continue
        # "It is now safe to turn off your computer": a box in the middle, no task bar; it stays
        if dialog(im) and time.time() - t0 > 12: seen += 1
        else: seen = 0
        if seen > 4: break
    qmp('shot', VM + '/off.png'); qmp('quit'); t1 = time.time()
    while running() and time.time() - t1 < 15: time.sleep(0.5)
    print('off' if not running() else 'STILL RUNNING', '' if seen > 4 else '(the "safe to turn off" box was not seen, see %s/off.png)' % VM)
def mc(s, d, img): subprocess.run(['mcopy', '-o', '-i', img, s, d], check=True)
def exists(d, img): return subprocess.run(['mdir', '-i', img, d], capture_output=True).returncode == 0
def mkdirs(d, img):
    p = '::'
    for x in d[2:].strip('/').split('/'):
        if x: p += '/' + x; subprocess.run(['mmd', '-i', img, '-D', 's', p], capture_output=True)
def deploy():
    """renew the files of an installed REX (REXSETUP made the folder); a first deploy makes the folders"""
    need_off(); os.environ['TZ'] = 'Europe/Istanbul'; b = REPO + '/bin/x86'; R = '::/REXAPPS/REX/'; img, _ = disk('C:/')
    for d in ('ROSRT', 'REXFONTS', 'MSI'): mkdirs(R + d, img)
    for f in ('REXCORE.dll', 'REXSHIM.dll', 'REXLDR.exe', 'REXLDR.com', 'REXUNI.dll', 'REXK.SYS', 'REXRUND.exe', 'REXDX.dll', 'REXNONE.exe', 'REXCFG.exe', 'REXPATCH.exe', 'REXPROP.dll', 'REXUNINS.exe'):
        if os.path.exists(b + '/' + f): mc(b + '/' + f, R + f.upper(), img)
    for f, g in (('net/x86/REXNET.DLL', 'REXNET.DLL'), ('dwrite/x86/REXDW.DLL', 'REXDW.DLL')):
        if os.path.exists(REPO + '/runtime/' + f): mc(REPO + '/runtime/' + f, R + g, img)
    r = REPO + '/runtime/rosrt'; n83 = {'windowscodecs.dll': 'WINCODEC.DLL'}
    for f in sorted(os.listdir(r)):
        if f.lower().endswith(('.dll', '.tlb')): mc(r + '/' + f, R + 'ROSRT/' + n83.get(f.lower(), f.upper()), img)
    here = {n83.get(f.lower(), f.upper()) for f in os.listdir(r)}
    for l in subprocess.run(['mdir', '-b', '-i', img, R + 'ROSRT'], capture_output=True, text=True).stdout.split():
        g = l.split('/')[-1]
        if g.upper().endswith(('.DLL', '.PEM')) and g.upper() not in here: subprocess.run(['mdel', '-i', img, R + 'ROSRT/' + g], capture_output=True); print('gone from ROSRT:', g)
    o = subprocess.run(['python3', REPO + '/tools/mkpkg.py', '--rosrt-ini', r], capture_output=True)
    if o.returncode == 0 and b'[copy]' in o.stdout:
        t = tempfile.NamedTemporaryFile(delete=False, dir=TMP); t.write(o.stdout.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')); t.close(); mc(t.name, R + 'ROSRT/ROSRT.INI', img); os.unlink(t.name)
    for f in sorted(os.listdir(REPO + '/runtime/fonts')):
        if f.lower().endswith('.ttf') and (f == 'MARLETT.TTF' or not exists(R + 'REXFONTS/' + f, img)): mc(REPO + '/runtime/fonts/' + f, R + 'REXFONTS/' + f.upper(), img)
    mc(r + '/msiexec.exe', R + 'MSI/MSIEXEC.EXE', img)
    t = tempfile.mkdtemp(dir=TMP); subprocess.run(['python3', REPO + '/tools/mkapps.py', t + '/APPS'], check=True, capture_output=True)
    subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', img, t + '/APPS', R], check=True); shutil.rmtree(t)
    print('deployed', REPO)
def mkiso(src, iso):
    subprocess.run(['genisoimage', '-quiet', '-J', '-joliet-long', '-l', '-r', '-V', 'REXTEST', '-o', iso, src], check=True)
def mkd(mb=2000):
    """D: = one primary FAT16 partition (type 6) from sector 63 on, long names allowed; a sparse file on the host"""
    import struct
    need_off(); hd, sp = (255, 63) if mb > 504 else (16, 63); cyl = mb * 2048 // (hd * sp); total = cyl * hd * sp
    with open(IMGD, 'wb') as f:
        f.truncate(total * 512); m = bytearray(512); n = total - 63
        def chs(l): c = l // (hd * sp); h = l // sp % hd; s = l % sp + 1; return bytes([h, s | (c >> 2 & 0xc0), c & 255])
        m[446:462] = bytes([0x80 if False else 0]) + chs(63) + b'\x06' + chs(total - 1) + struct.pack('<II', 63, n); m[510:] = b'\x55\xaa'; f.write(m)
    subprocess.run(['mformat', '-i', IMGD + '@@%d' % OFFD, '-h', str(hd), '-n', str(sp), '-T', str(n), '-H', '63', '-c', '64' if n * 512 > 1 << 30 else '32', '-r', '32', '-v', 'PROGRAMS', '::'], check=True)
    subprocess.run(['mdir', '-i', IMGD + '@@%d' % OFFD, '::/'])
def boot(a):
    if running(): shutdown()
    if running(): sys.exit('the VM does not stop')
    if 'deploy' in a: deploy()
    try: os.unlink(SOCK)
    except OSError: pass
    fl = VM + '/flop.img'
    if not os.path.exists(fl): subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True)
    vga = ([x[4:] for x in a if x.startswith('vga=')] or [C.get('vga', 'std')])[0]
    cmd = [os.environ.get('QEMU', C.get('qemu', '/opt/qemu-fpu/run.sh')), '-M', 'pc', '-accel', 'tcg,tb-size=' + os.environ.get('TBSIZE', '96'), '-m', os.environ.get('MEM', str(C['mem'])), '-cpu', os.environ.get('CPU', C['cpu']), '-smp', '1', '-vga', vga,
           '-display', 'none', '-rtc', 'base=localtime', *(['-icount', C['icount']] if C.get('icount') else []), '-boot', 'c', '-qmp', 'unix:%s,server,nowait' % SOCK]
    if C.get('ahci'): cmd += ['-device', 'ich9-ahci,id=ahci', '-drive', 'id=hd0,file=%s,format=%s,if=none,cache=unsafe%s' % (IMGC, C['fmt'], AIO), '-device', 'ide-hd,drive=hd0,bus=ahci.0']
    else: cmd += ['-drive', 'file=%s,format=%s,if=ide,index=0,cache=unsafe%s' % (IMGC, C['fmt'], AIO)]
    if os.path.exists(IMGD) and C.get('ahci'): cmd += ['-drive', 'id=hd1,file=%s,format=raw,if=none,cache=unsafe%s' % (IMGD, AIO), '-device', 'ide-hd,drive=hd1,bus=ahci.1']
    elif os.path.exists(IMGD): cmd += ['-drive', 'file=%s,format=raw,if=ide,index=1,cache=unsafe%s' % (IMGD, AIO)]
    cmd += ['-drive', 'file=%s,format=raw,if=floppy,index=0' % fl]
    cd = [x[3:] for x in a if x.startswith('cd=')]
    if cd and os.path.isdir(cd[0]): mkiso(cd[0], VM + '/cd0.iso'); cd = [VM + '/cd0.iso']
    if C.get('ahci'): cmd += ['-drive', 'id=cd,if=none,media=cdrom,readonly=on' + (',file=%s,format=raw' % cd[0] if cd else ''), '-device', 'ide-cd,drive=cd,bus=ahci.2']
    elif 'nocd' not in a: cmd += ['-drive', 'id=cd,if=ide,index=2,media=cdrom,readonly=on' + (',file=%s,format=raw' % cd[0] if cd else '')]
    if 'gdb' in a: cmd += ['-gdb', 'unix:%s/gdb.sock,server,nowait' % VM]
    if 'net' not in a: cmd += ['-nic', 'none']
    if C.get('tablet'): cmd += ['-usb', '-device', 'usb-tablet']
    cmd += os.environ.get('EXTRA', '').split()
    subprocess.Popen(cmd, stdout=open(VM + '/qemu.log', 'w'), stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, start_new_session=True)
    t0 = time.time()
    while not os.path.exists(SOCK) and time.time() - t0 < 20: time.sleep(0.3)
    if 'nowait' in a: return
    mx = int(os.environ.get('BOOTMAX', '400')); logged = 0
    while time.time() - t0 < mx:
        im = grab()
        if taskbar(im): break
        if C.get('logon') and dialog(im) and logged < 4:
            time.sleep(1.5); keys(C['logon']); logged += 1; print('logon box after %.0f s' % (time.time() - t0)); time.sleep(6)
        time.sleep(2)
    else: qmp('shot', VM + '/boot.png'); sys.exit('no desktop - see %s/boot.png' % VM)
    settle(5, 90); print('booted: desktop, settled after %.0f s' % (time.time() - t0))
def wait_diff(ref, mx, tol=0.004):
    t0 = time.time()
    while time.time() - t0 < mx:
        time.sleep(0.4); im = grab()
        if diff(im, ref) > tol: return im
    return None
def run(cl):
    """Start menu, Run...: each step is looked at (a slow guest loses keys otherwise)"""
    a = grab()
    if a is not None: a.save(VM + '/ref.png')
    if C.get('winr'):
        for n in range(4):
            keys([C['winr']]); t0 = time.time()
            while time.time() - t0 < 15:                      # the Run box of XP: its blue title at the lower left
                time.sleep(0.7); im = grab()
                if im is not None and im.size == (640, 480) and all(im.getpixel((x, 266))[2] > 180 and im.getpixel((x, 266))[0] < 110 for x in (60, 120, 180, 240)) and im.getpixel((30, 420))[0] > 220:
                    time.sleep(0.8); qmp('type', cl, 'wait', 0.8, 'key', 'ret'); return
            keys(['esc', '@1'])
        print('the Run dialog did not open'); return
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
    """the REX binaries to a running guest through the CD drive"""
    t = VM + '/upcd'; shutil.rmtree(t, ignore_errors=True); os.makedirs(t); os.environ['TZ'] = 'Europe/Istanbul'; L = C['cdletter']
    for f in which or ('REXCORE.dll', 'REXSHIM.dll', 'REXLDR.exe', 'REXUNI.dll', 'REXRUND.exe'):
        g = f if '/' in f else REPO + '/bin/x86/' + f
        shutil.copy(g, t + '/' + os.path.basename(f).upper()); os.utime(t + '/' + os.path.basename(f).upper())
    n = int(time.time()) % 100000
    open(t + '/UP.BAT', 'w', newline='').write('@echo off\r\nattrib -r C:\\REXAPPS\\REX\\*.*\r\ncopy %s:\\REX*.* C:\\REXAPPS\\REX\r\nattrib -r C:\\REXAPPS\\REX\\*.*\r\necho ok%d > C:\\UPOK.TXT\r\n' % (L, n))
    cdin(t); time.sleep(3); run('cmd /c %s:\\UP.BAT' % L); t0 = time.time()
    while time.time() - t0 < 120:
        time.sleep(3)
        if C['off'] is None: settle(3, 60); break
        if ('ok%d' % n) in subprocess.run(['mtype', '-i', disk('C:/')[0], '::/UPOK.TXT'], capture_output=True, text=True).stdout: break
    else: print('up: the guest did not report the end'); return
    print('copied')
def unpause():
    """a debugger that was killed at a breakpoint leaves the guest stopped: go on (not while one is attached)"""
    if not running(): return
    for p in subprocess.run(['pgrep', '-f', 'gdb .*ntgx.py'], capture_output=True, text=True).stdout.split():
        try: e = open('/proc/%s/environ' % p, 'rb').read().split(b'\0')
        except OSError: continue
        if ('GVM=' + VM).encode() in e: return
    if 'paused' in qmp('hmp', 'info status').stdout:
        if os.path.exists(VM + '/gdb.sock'): subprocess.run(['timeout', '20', 'gdb', '-q', '-batch', '-ex', 'set architecture i386', '-ex', 'target remote %s/gdb.sock' % VM, '-ex', 'detach'], capture_output=True)
        qmp('hmp', 'cont')
def main():
    a = sys.argv[1:]
    if not a: print(__doc__); return
    c, a = a[0], a[1:]
    if c in ('run', 'rex', 'shot', 'settle', 'ready', 'change', 'q', 'off', 'up'): unpause()
    if c == 'boot': boot(a)
    elif c == 'deploy': deploy()
    elif c == 'off': shutdown()
    elif c == 'kill': qmp('quit'); time.sleep(2); print('off' if not running() else 'STILL RUNNING')
    elif c == 'run': run(' '.join(a))
    elif c == 'up': up(a)
    elif c == 'mkd': mkd(int(a[0]) if a else 2000)
    elif c == 'rex': run('C:\\REXAPPS\\REX\\REXLDR.EXE ' + ' '.join(a))
    elif c == 'shot': print(qmp('shot', os.path.abspath(a[0])).stdout.strip())
    elif c == 'settle': print('settled' if settle(float(a[0]), float(a[1]) if len(a) > 1 else 300) else 'still changing')
    elif c == 'ready': print('ready' if ready(float(a[0]), float(a[1]) if len(a) > 1 else 300) else 'no window, or it goes on changing')
    elif c == 'change': print('changed' if change(float(a[0]) if a else 300) else 'no change')
    elif c == 'q': r = qmp(*a); print((r.stdout + r.stderr).strip())
    elif c == 'fl':
        fl = VM + '/flop%d.img' % (int(time.time()) % 2); subprocess.run(['mformat', '-C', '-f', '1440', '-i', fl, '::'], check=True)
        for f in a: subprocess.run(['mcopy', '-o', '-i', fl, f, '::/' + os.path.basename(f).upper()], check=True)
        r = qmp('hmp', 'change floppy0 %s raw' % fl); print((r.stdout + r.stderr).strip()[-200:])
    elif c == 'flget':
        fl = max(glob.glob(VM + '/flop*.img'), key=os.path.getmtime); o = subprocess.run(['mtype', '-i', fl, '::/' + a[0]], capture_output=True); sys.stdout.buffer.write(o.stdout); sys.stderr.buffer.write(o.stderr)
    elif c == 'cd':
        if a[0] == 'none': print(qmp('hmp', 'eject -f cd').stdout.strip()); return
        cdin(os.path.abspath(a[0]))
    elif c == 'state': print('running' if running() else 'off')
    elif c == 'put':
        need_off(); img, d = disk(a[-1]); b = d.rsplit('/', 1)[-1]
        if len(a) == 2 and os.path.isfile(a[0]) and not a[-1].endswith(('/', '\\')) and '.' in b: mkdirs(d[:-len(b)], img); mc(a[0], d, img); return
        mkdirs(d, img)
        for s in a[:-1]: subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', img, s, d.rstrip('/') + '/'], check=True)
    elif c == 'tree':
        need_off(); img, d = disk(a[1]); mkdirs(d, img)
        for f in sorted(os.listdir(a[0])): subprocess.run(['mcopy', '-s', '-o', '-Q', '-i', img, a[0].rstrip('/') + '/' + f, d.rstrip('/') + '/'], check=True)
    elif c == 'get':
        img, d = disk(a[0]); o = subprocess.run(['mtype', '-i', img, d], capture_output=True)
        if len(a) > 1: open(a[1], 'wb').write(o.stdout)
        else: sys.stdout.buffer.write(o.stdout)
        if o.returncode: sys.exit(o.stderr.decode('latin1'))
    elif c == 'ls': img, d = disk(a[0]); subprocess.run(['mdir', '-a', '-i', img, d])
    elif c == 'rm': need_off(); img, d = disk(a[0]); subprocess.run(['mdel', '-i', img, d])
    elif c == 'mkdir': need_off(); img, d = disk(a[0]); mkdirs(d, img)
    elif c == 'rmdir': need_off(); img, d = disk(a[0]); subprocess.run(['mdeltree', '-i', img, d])
    else: sys.exit('unknown command ' + c + '\n' + __doc__)
main()
