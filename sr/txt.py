# txt.py - gdb side: text output calls whose string contains TXT (environment), and exceptions (but the loader's own), of process PN
#   VM=... PN=GAL TXT=Ready OUT=... timeout N gdb -q -batch -x txt.py
import gdb, struct, os, json
src = open('/home/claude/sr/ntg.py').read().split("B = {}")[0]
exec(src)
want = os.environ.get('TXT', '')
bps = {A['GDI32!EXTTEXTOUTW']: 'ExtTextOutW', A['GDI32!TEXTOUTW']: 'TextOutW', A['GDI32!EXTTEXTOUTA']: 'ExtTextOutA', A['NTDLL!KIUSEREXCEPTIONDISPATCHER']: 'exc'}
for a in bps: gdb.execute('hbreak *0x%x' % a)
n = 0
w('watching text %r in %s' % (want, PN))
while n < MAXN:
    try: gdb.execute('continue', to_string=True)
    except Exception as e: w('stop %s' % e); break
    e = reg('eip'); f = bps.get(e)
    if not f: continue
    sp = reg('esp'); a = [u32(sp + 4 * i) for i in range(0, 10)]
    if f == 'exc':
        if PN not in pname(): continue
        er = u32(sp); ctx = u32(sp + 4); m = mods(); wh = where(u32(er + 12), m)
        if 'ntdll.dll+6d9d' in wh or u32(er) in (0x406d1388, 0xe06d7363, 0xe0434f4d): continue
        n += 1; w('EXC %08x at %s  info %x %x' % (u32(er), wh, u32(er + 20), u32(er + 24)))
        w('   eax %x ebx %x ecx %x edx %x esi %x edi %x ebp %x esp %x' % tuple(u32(ctx + o) for o in (0xb0, 0xa4, 0xac, 0xa8, 0xa0, 0x9c, 0xb4, 0xc4)))
        w('   chain ' + chain(u32(ctx + 0xc4), m)); continue
    if f == 'TextOutW': s, cnt, x, y, opt, rc, dx = a[4], a[5], a[2], a[3], 0, 0, 0
    else: x, y, opt, rc, s, cnt, dx = a[2], a[3], a[4], a[5], a[6], a[7], a[8]
    if cnt > 400: cnt = 400
    t = '' if opt & 0x10 else rd(s, cnt * 2).decode('utf-16le', 'replace') if f != 'ExtTextOutA' else rd(s, cnt).decode('latin1')
    if want and want not in t: continue
    if PN not in pname(): continue
    n += 1; r = struct.unpack('<4i', rd(rc, 16)) if rc else None
    d = struct.unpack('<%di' % min(cnt, 12), rd(dx, 4 * min(cnt, 12))) if dx else None
    sx = lambda v: v - (1 << 32) if v & 0x80000000 else v
    w('%s dc %x at %d,%d opt %x rect %s dx %s n %d %r' % (f, a[1], sx(x), sx(y), opt, r, d, cnt, t)); w('   chain ' + chain(sp, mods(), 500, 24))
w('end'); out.close(); gdb.execute('delete'); gdb.execute('detach')
