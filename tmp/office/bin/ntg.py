# ntg.py - gdb side of the NT 3.1 test VMs (a gdb Python script)
#   VM=/home/claude/vm/NAME PN=PROGRAM MODE=exc|file|api timeout 300 gdb -q -batch -x /home/claude/sr/ntg.py
# start the VM with "vm.py boot gdb ...", start this, THEN start the program (it slows the guest a little).
#   PN    part of the process name to watch (upper case; default: every process)
#   OUT   output file (default $VM/ntg.out), written line by line
#   MAXN  stop after so many events (default 400)
#   exc   every exception (code, module+offset, registers, call chain as module+offset, delay-load names) and process ends
#   file  CreateFile, GetFileAttributes, FindFirstFile, LoadLibrary, registry, environment, mappings with their results
#   api   BP="USER32!SetWindowPos,GDI32!BitBlt,0x7c123456,..." : arguments (N dwords, NARG=6) , result, caller chain (CHAIN=1)
#         names are looked up in the system DLLs of the NT 3.1 test image; other addresses: base from an "exc" run + offset
import gdb, struct, json, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM = os.environ.get('VM', '/home/claude/vm/C'); PN = os.environ.get('PN', '').upper(); MODE = os.environ.get('MODE', 'exc')
MAXN = int(os.environ.get('MAXN', '400')); NARG = int(os.environ.get('NARG', '6')); CHAIN = os.environ.get('CHAIN', '0') == '1'
gdb.execute("target remote %s/gdb.sock" % VM); inf = gdb.selected_inferior()
out = open(os.environ.get('OUT', VM + '/ntg.out'), 'w')
def w(s): out.write(s + '\n'); out.flush()
def u32(a):
    try: return struct.unpack('<I', bytes(inf.read_memory(a, 4)))[0]
    except Exception: return 0
def rd(a, n):
    while n > 0:
        try: return bytes(inf.read_memory(a, n))
        except Exception: n //= 2
    return b''
def ws(a): return 'NULL' if not a else '#%d' % a if a < 0x10000 else rd(a, 520).decode('utf-16le', 'replace').split('\0')[0]
def cs(a): return 'NULL' if not a else '#%d' % a if a < 0x10000 else rd(a, 260).split(b'\0')[0].decode('latin1')
def reg(r): return int(gdb.parse_and_eval('$' + r)) & 0xffffffff
def peb(): return u32(reg('fs_base') + 0x30)
def pname():
    try:
        pp = u32(peb() + 0x10); ln = u32(pp + 0x38) & 0xffff; buf = u32(pp + 0x3c)
        if buf < 0x10000: buf += pp
        return rd(buf, min(ln, 200)).decode('utf-16le', 'replace').upper()
    except Exception: return '?'
def mods():
    r = []; head = u32(peb() + 0xc) + 0xc; e = u32(head); k = 0
    while e and e != head and k < 160:
        base = u32(e + 0x18); ln = u32(e + 0x2c) & 0xffff
        if base: r.append((base, u32(base + u32(base + 0x3c) + 0x50), rd(u32(e + 0x30), min(ln, 80)).decode('utf-16le', 'replace')))
        e = u32(e); k += 1
    return sorted(r)
def where(a, m):
    for b, s, n in m:
        if b <= a < b + s: return '%s+%x' % (n, a - b)
    return '%08x' % a
def chain(sp, m, n=700, mx=60):
    r = []; blk = rd(sp, n * 4)
    for i in range(0, len(blk) - 3, 4):
        v = struct.unpack_from('<I', blk, i)[0]
        if not any(b <= v < b + s for b, s, _ in m): continue
        pre = rd(v - 7, 7)
        if len(pre) == 7 and (pre[2] == 0xe8 or (pre[5] == 0xff and pre[6] & 0x38 == 0x10) or (pre[4] == 0xff and pre[5] & 0x38 == 0x10) or (pre[1] == 0xff and pre[2] & 0x38 == 0x10)):
            r.append(where(v, m))
            if len(r) >= mx: break
    return ' '.join(r)
A = json.load(open('/home/claude/sr/nt31api.json'))
if MODE == 'exc': names = ['ntdll!KiUserExceptionDispatcher', 'KERNEL32!ExitProcess', 'KERNEL32!TerminateProcess']
elif MODE == 'file':
    names = ['ADVAPI32!' + n for n in ('RegOpenKeyExW', 'RegOpenKeyExA', 'RegQueryValueExW', 'RegQueryValueExA')] + \
            ['KERNEL32!' + n for n in ('CreateFileW', 'CreateFileA', 'GetFileAttributesW', 'GetFileAttributesA', 'FindFirstFileW', 'CreateFileMappingW', 'CreateFileMappingA',
             'MapViewOfFileEx', 'LoadLibraryExW', 'LoadLibraryExA', 'GetEnvironmentVariableW', 'OutputDebugStringA', 'CreateProcessW')] + ['ntdll!KiUserExceptionDispatcher']
else: names = [x.strip() for x in os.environ['BP'].split(',') if x.strip()]
B = {}
for n in names:
    a = int(n, 16) if n.lower().startswith('0x') else A.get(n.upper())
    if a: B[a] = n
    else: w('unknown name ' + n)
for a in B: gdb.execute("hbreak *0x%x" % a)
n = 0; rets = {}
w('watching %s in %s' % (MODE, PN or 'all processes'))
while n < MAXN:
    try: gdb.execute("continue", to_string=True)
    except KeyboardInterrupt: w('interrupted'); break
    except Exception as e: w('stop %s' % e); break
    eip = reg('eip'); esp = reg('esp'); fs = reg('fs_base')
    if eip in rets and fs in rets[eip][1]:
        bn, d = rets[eip]; t = d.pop(fs); v = reg('eax'); ex = ''
        if t[1] and v == 0: ex = ' = ' + (ws(t[1]) if t[2] else cs(t[1]))
        w('%s -> %x%s' % (t[0], v, ex))
        if not d: gdb.execute('delete %d' % bn); del rets[eip]
        if eip not in B: continue
    if eip not in B: continue
    pn = pname()
    if PN and PN not in pn: continue
    n += 1; f = B[eip].split('!')[-1]; a = [u32(esp + 4 * i) for i in range(1, 13)]; r = u32(esp)
    if f == 'KiUserExceptionDispatcher':
        er = u32(esp); ctx = u32(esp + 4); m = mods(); sp = u32(ctx + 0xc4)
        w('[%s] EXC %08x at %s  info %x %x' % (pn.split('\\')[-1], u32(er), where(u32(er + 12), m), u32(er + 20), u32(er + 24)))
        w('   eax %x ebx %x ecx %x edx %x esi %x edi %x ebp %x esp %x' % tuple(u32(ctx + o) for o in (0xb0, 0xa4, 0xac, 0xa8, 0xa0, 0x9c, 0xb4, 0xc4)))
        if u32(er) in (0xc06d007e, 0xc06d007f):
            d = u32(er + 20); w('   delay load: %s ! %s' % (cs(u32(d + 12)), cs(u32(d + 20)) if u32(d + 16) else '#%d' % u32(d + 20)))
        if u32(er) == 0xe06d7363:                    # a C++ exception: its type and the first words of the object
            ob, ti = u32(er + 24), u32(er + 28); ca = u32(ti + 12); names = []
            for i in range(min(u32(ca), 6)): t2 = u32(u32(ca + 4 + 4 * i) + 4); names.append(cs(t2 + 8))
            ow = [u32(ob + 4 * i) for i in range(6)]
            tx = rd(ob, 700).split(b'\0'); tx = [t.decode('latin1') for t in tx if len(t) > 5]
            if tx: w('   C++ text ' + ' | '.join(tx)[:900])
            w('   C++ %s object %s %s' % (' '.join(names), ' '.join('%x' % v for v in ow), ' '.join(repr(ws(v))[:80] for v in ow if v > 0x10000 and len(ws(v)) > 2)[:300]))
        w('   chain ' + chain(sp, m, int(os.environ.get('CHN', '700')), int(os.environ.get('CHM', '60'))))
        if u32(er) not in seen if 'seen' in globals() else True:
            seen = globals().setdefault('seen', set()); seen.add(u32(er)); w('   modules ' + ' '.join('%s=%x' % (q[2], q[0]) for q in m))
        continue
    if f in ('ExitProcess', 'TerminateProcess'):
        w('[%s] %s(%x, %x)' % (pn.split('\\')[-1], f, a[0], a[1])); w('   chain ' + chain(esp, mods())); continue
    wd = f.endswith('W'); S = ws if wd else cs; dat = 0
    if MODE == 'api': t = '%s(%s)' % (f, ' '.join('%x' % v for v in a[:NARG]))
    elif f.startswith('RegOpen'): t = '%s %x %s' % (f, a[0], S(a[1]))
    elif f.startswith('RegQuery'): t = '%s %x %s' % (f, a[0], S(a[1])); dat = a[4]
    elif f.startswith('CreateFileMapping'): t = '%s h=%x prot=%x size=%x' % (f, a[0], a[2], a[4])
    elif f.startswith('MapView'): t = '%s h=%x acc=%x off=%x size=%x' % (f, a[0], a[1], a[3], a[4])
    elif f.startswith('CreateProcess'): t = '%s %s | %s' % (f, S(a[0]), S(a[1]))
    else: t = '%s %s' % (f, S(a[0]))
    if MODE == 'api' and os.environ.get('ENTRY'): w('  > %s %s' % (t, ' | '.join(repr((ws if wd else cs)(v))[:60] for v in a[:NARG] if v >= 0x10000)))
    m = mods() if MODE == 'api' else None
    t = '[%s] %s' % (where(r, m) if m else '%x' % r, t)
    if CHAIN and m: t += '\n   chain ' + chain(esp, m, 400, 30) + '\n  '
    if r not in rets:
        gdb.execute('hbreak *0x%x' % r); rets[r] = (gdb.breakpoints()[-1].number, {})
    rets[r][1][fs] = (t, dat, wd)
w('end'); out.close(); gdb.execute('detach')
