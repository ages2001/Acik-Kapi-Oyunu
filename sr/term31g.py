import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
BPS = {0x771acb74: 'NtTerminateProcess', 0x771ace40: 'KiUserExceptionDispatcher', 0x771ac890: 'NtRaiseHardError'}
for a in BPS: gdb.execute("hbreak *0x%x" % a)
out = open('/home/claude/vm/C/term31g.out', 'w')
hits = 0
while hits < 400:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    hits += 1
    tebs = [pg for pg in range(0x7ffd0000, 0x7ffff000, 0x1000) if u32(pg + 0x18) == pg]
    teb = None
    for t in tebs:
        lo, hi = u32(t + 8), u32(t + 4)
        if lo and hi and lo <= esp < hi: teb = t
    if not teb and tebs: teb = tebs[0]
    peb = u32(teb + 0x30) if teb else None
    mods = []
    ldr = u32(peb + 0x0c) if peb else None
    if ldr:
        head = ldr + 0x0c; e = u32(head); n = 0
        while e and e != head and n < 80:
            base = u32(e + 0x18); ln = rd(e + 0x2c, 8)
            name = '?'
            if ln:
                L, M, B = struct.unpack('<HHI', ln); nm = rd(B, L)
                if nm: name = nm.decode('utf-16le', 'replace').split('\\')[-1]
            pe = u32(base + 0x3c) if base else None
            size = u32(base + pe + 0x50) if (base and pe is not None and pe < 0x1000) else 0
            mods.append((base or 0, size or 0, name)); e = u32(e); n += 1
    exe = mods[0][2] if mods else '?'
    def sym(v):
        for b, s, nm in mods:
            if b and b <= v < b + s: return "%s+%x" % (nm, v - b)
        return None
    out.write('SEEN %s %s\n' % (BPS.get(eip, hex(eip)), exe)); out.flush()
    if exe == '?' and BPS.get(eip) == 'KiUserExceptionDispatcher':
        rec = u32(esp); ctx = u32(esp + 4)
        if rec and ctx and u32(rec) == 0xc0000005:
            ce = u32(ctx + 0xc4) or 0
            out.write("  RAW exc addr=%08x stack: %s\n" % (u32(rec + 12) or 0, ' '.join('%08x' % (u32(ce + 4 * q) or 0) for q in range(40))))
            out.flush()
    if exe.lower() not in (__import__('os').environ.get('EXE','firefox.exe'), '?'):
        continue
    out.write("HIT %s exe=%s esp=%08x teb=%s\n" % (BPS.get(eip, hex(eip)), exe, esp, hex(teb) if teb else None))
    if BPS.get(eip) == 'NtTerminateProcess':
        out.write("  args handle=%08x status=%08x\n" % (u32(esp + 4) or 0, u32(esp + 8) or 0))
    if BPS.get(eip) == 'KiUserExceptionDispatcher':
        rec = u32(esp); ctx = u32(esp + 4)
        if rec and u32(rec) == 0x0eedfade:
            obj = u32(rec + 24)
            vmt = u32(obj) if obj else None
            nm = rd(u32(vmt - 0x38), 40) if vmt else None     # vmtClassName (Delphi 32-bit: -56)
            msg = u32(obj + 4) if obj else None
            mt = rd(msg, 160) if msg else None
            out.write("  DELPHI class=%r msg=%r addr=%08x\n" % (nm, mt, u32(rec + 20) or 0))
        if rec and u32(rec) == 0xe06d7363:
            ti = u32(rec + 28); names = []
            cta = u32(ti + 12) if ti else None
            n = u32(cta) if cta else 0
            for k in range(min(n or 0, 6)):
                ct = u32(cta + 4 + 4 * k); td = u32(ct + 4) if ct else None
                nm = rd(td + 8, 80) if td else None
                if nm: names.append(nm.split(b'\0')[0].decode('latin1'))
            obj = u32(rec + 24)
            out.write("  CXX %s obj=%08x words=%s\n" % (names, obj or 0, ' '.join('%08x' % (u32(obj + 4 * q) or 0) for q in range(6)) if obj else ''))
        if rec and u32(rec) == 0x40010006:
            sp = u32(rec + 24); txt = rd(sp, min(u32(rec + 20) or 0, 400)) if sp else None
            out.write("  DEBUGSTRING %r\n" % (txt,))
        if rec: out.write("  exc code=%08x addr=%08x %s info=%08x %08x\n" % (u32(rec) or 0, u32(rec + 12) or 0, sym(u32(rec + 12) or 0), u32(rec + 20) or 0, u32(rec + 24) or 0))
        if ctx and True:
            regs = dict(zip(['edi','esi','ebx','edx','ecx','eax','ebp','eip','cs','efl','esp'], [u32(ctx + o) or 0 for o in (0x9c,0xa0,0xa4,0xa8,0xac,0xb0,0xb4,0xb8,0xbc,0xc0,0xc4)]))
            out.write("  ctx %s\n" % ' '.join('%s=%08x' % kv for kv in regs.items()))
            ce = regs['esp']
            out.write("  rawstack %s\n" % ' '.join('%08x' % (u32(ce + 4 * q) or 0) for q in range(12)))
            da = __import__('os').environ.get('DUMPADDR')
            if da:
                da = int(da, 16)
                out.write("  dump %08x: %s\n" % (da, ' '.join('%08x' % (u32(da + 4 * q) or 0) for q in range(160))))
            for q in range(-96, 0):
                vv = u32(ce + 4 * q) or 0; sy = sym(vv)
                if sy: out.write("   below esp%d %s\n" % (4 * q, sy))
            for k in range(0, 0x400, 4):
                v = u32(ce + k)
                if v is None: break
                sy = sym(v)
                if sy: out.write("   ctx.esp+%x %s\n" % (k, sy))
            dc = int(__import__('os').environ.get('DEEPCODE', '0'), 16)
            if dc and u32(rec) == dc:
                lim = u32(teb + 4) if teb else None
                blk = rd(ce, (lim - ce)) if lim and lim > ce else None
                if blk:
                    out.write("  DEEP %x bytes\n" % len(blk))
                    for q in range(0, len(blk) - 3, 4):
                        sy = sym(struct.unpack('<I', blk[q:q+4])[0])
                        if sy: out.write("   d+%x %s\n" % (q, sy))
            if hits < 3 or True: [out.write("  mod %08x %08x %s\n" % (b, sz, nm)) for b, sz, nm in sorted(mods) if True]
    if BPS.get(eip) == 'NtRaiseHardError':
        out.write("  status=%08x\n" % (u32(esp + 4) or 0))
    k = 0; a = esp; cnt = 0
    while k < 0x1000 and cnt < 40:
        v = u32(a + k)
        if v is None: break
        s = sym(v)
        if s: out.write("   esp+%x %s\n" % (k, s)); cnt += 1
        k += 4
    out.flush()
out.close()
gdb.execute("detach")
