import gdb, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
inf = gdb.selected_inferior()
def rd(a, n):
    try: return bytes(inf.read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
gdb.execute("hbreak *0x7788a3e0")
out = open('/home/claude/vm/C/stk.out', 'w')
for attempt in range(40):
    gdb.execute("continue")
    cr3 = int(gdb.parse_and_eval("$cr3")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if u32(esp) != 0x004c128e: continue
    mods = []
    tebs = []
    for pg in range(0x7ff00000, 0x7ffff000, 0x1000):
        if u32(pg + 0x18) == pg: tebs.append(pg)
    out.write("tebs %s\n" % [hex(t) for t in tebs])
    peb = u32(tebs[0] + 0x30) if tebs else None
    out.write("peb %s\n" % (hex(peb) if peb else None))
    for off in (0x08, 0x0c, 0x10, 0x14, 0x18):
        out.write("  peb+%x = %s\n" % (off, hex(u32(peb + off) or 0) if peb else None))
    ldr = u32(peb + 0x0c) if peb else None
    out.write("cr3=%08x ldr=%s\n" % (cr3, hex(ldr) if ldr else None))
    if ldr:
        head = ldr + 0x0c; e = u32(head); n = 0
        while e and e != head and n < 80:
            base = u32(e + 0x18); size = u32(e + 0x20); ln = rd(e + 0x2c, 8)
            if ln:
                L, M, B = struct.unpack('<HHI', ln); nm = rd(B, L)
                name = nm.decode('utf-16le', 'replace') if nm else '?'
            else: name = '?'
            pe = u32((base or 0) + 0x3c) if base else None
            size = u32(base + pe + 0x50) if (base and pe is not None and pe < 0x1000) else 0
            mods.append((base or 0, size or 0, name)); e = u32(e); n += 1
    for m in sorted(mods): out.write("  mod %08x %08x %s\n" % m)
    def sym(v):
        for b, s, nm in mods:
            if b and b <= v < b + s: return "%s+%x" % (nm, v - b)
        return None
    for teb in tebs:
        base = u32(teb + 4); lim = u32(teb + 8); tid = u32(teb + 0x24)
        if not base or not lim: continue
        out.write("TEB %08x tid=%s stack %08x..%08x\n" % (teb, tid, lim, base))
        a = lim
        while a < base:
            v = u32(a)
            if v is not None:
                s = sym(v)
                if s or (tid == 60 and a >= 0x5cf800): out.write("   %08x: %08x %s\n" % (a, v, s or ''))
            a += 4
    break
out.close()
gdb.execute("detach")
