# samp31.py: sample where the CPU is (N times, a second apart), with the
# kernel module list (PsLoadedModuleList via the KTHREAD->process walk is hard: use the
# loader data of the current process for user addresses and a fixed list for kernel ones)
import gdb, struct, os, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
out = open('/home/claude/vm/C/samp31.out', 'w')
inf = None
def rd(a, n):
    try: return bytes(gdb.selected_inferior().read_memory(a, n))
    except Exception: return None
def u32(a):
    b = rd(a, 4); return struct.unpack('<I', b)[0] if b else None
def mods():
    # PsLoadedModuleList: the first entry's Blink from ntoskrnl's own entry - found by scanning
    # ntoskrnl's data for a LIST_ENTRY whose first entry has DllBase 0x80100000
    res = []
    global LST
    lst = LST
    if not lst: return res
    e = u32(lst); n = 0
    while e and e != lst and n < 80:
        base = u32(e + 0x18); size = u32(e + 0x20); ln = rd(e + 0x2c, 8)
        nm = '?'
        if ln:
            L, M, B = struct.unpack('<HHI', ln); s = rd(B, L)
            if s: nm = s.decode('utf-16le', 'replace')
        res.append((base or 0, size or 0, nm)); e = u32(e); n += 1
    return res
LST = 0
def find_list():
    for a, n in ((0x80197000, 0xe000), (0x801a5000, 0xf000)):
        blk = rd(a, n)
        if not blk: continue
        for o in range(0, n - 8, 4):
            f, b = struct.unpack('<II', blk[o:o+8])
            if 0x80000000 <= f < 0xffff0000 and f != a + o and u32(f + 0x18) == 0x80100000 and u32(f + 4) == a + o:
                return a + o
    return 0
for i in range(int(os.environ.get('N', '10'))):
    gdb.execute("target remote /home/claude/vm/C/gdb.sock")
    eip = int(gdb.parse_and_eval("$eip")) & 0xffffffff
    esp = int(gdb.parse_and_eval("$esp")) & 0xffffffff
    if not LST: LST = find_list(); out.write("PsLoadedModuleList %08x\n" % LST)
    ms = mods()
    def sym(v):
        for b, s, nm in ms:
            if b and b <= v < b + s: return "%s+%x" % (nm, v - b)
        return None
    out.write("S%d eip=%08x %s esp=%08x\n" % (i, eip, sym(eip), esp))
    for k in range(0, 0x200, 4):
        v = u32(esp + k)
        if v is None: break
        s = sym(v)
        if s and not s.startswith('ntoskrnl') : out.write("   +%x %s\n" % (k, s))
    out.flush()
    gdb.execute("detach")
    time.sleep(1.5)
out.close()
