import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
A = int(os.environ.get('WADDR', '0x771d2018'), 16)
gdb.execute("watch *(unsigned int*)0x%x" % A)
out = open('/home/claude/vm/C/watch31.out', 'w')
def mods_of():
    tebs = [pg for pg in range(0x7ffd0000, 0x7ffff000, 0x1000) if u32(pg + 0x18) == pg]
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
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
            base = u32(e + 0x18); ln = rd(e + 0x2c, 8); name = '?'
            if ln:
                L, M, B = struct.unpack('<HHI', ln); nm = rd(B, L)
                if nm: name = nm.decode('utf-16le', 'replace').split('\\')[-1]
            pe = u32(base + 0x3c) if base else None
            size = u32(base + pe + 0x50) if (base and pe is not None and pe < 0x1000) else 0
            mods.append((base or 0, size or 0, name)); e = u32(e); n += 1
    return mods
hits = 0
while hits < 200:
    try: gdb.execute("continue")
    except Exception as e: out.write("stop %s\n" % e); break
    hits += 1
    v = u32(A); eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff; esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    mods = mods_of(); exe = mods[0][2] if mods else '?'
    def sym(x):
        for b, s, nm in mods:
            if b and b <= x < b + s: return "%s+%x" % (nm, x - b)
        return None
    out.write("HIT exe=%s val=%08x eip=%08x %s\n" % (exe, v or 0, eip, sym(eip)))
    if exe.lower() == os.environ.get('EXE', 'everyth.exe'):
        blk = rd(esp, 0x400) or b''
        out.write("   raw %s\n" % ' '.join('%08x' % struct.unpack('<I', blk[k:k+4])[0] for k in range(0, min(len(blk), 0x80), 4)))
        out.write("   mods %s\n" % ' '.join('%s@%08x/%x' % (nm, b, s2) for b, s2, nm in mods[:12]))
        for k in range(0, len(blk), 4):
            v2 = struct.unpack('<I', blk[k:k+4])[0]
            s = sym(v2)
            if s and not s.startswith('ntdll'): out.write("   esp+%x %s\n" % (k, s))
    out.flush()
out.close()
