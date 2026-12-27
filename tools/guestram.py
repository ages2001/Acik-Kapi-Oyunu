#!/usr/bin/env python3
"""guestram.py - read a frozen (or running) 32-bit Windows guest from its RAM

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/guestram.py dump    QMP.sock RAM.bin [SIZE_MB]
    python3 tools/guestram.py mods    RAM.bin CR3
    python3 tools/guestram.py threads RAM.bin CR3 [--sym MODULE.dll=FILE.sym] [--tail N]
    python3 tools/guestram.py read    RAM.bin CR3 ADDR WORDS
    python3 tools/guestram.py cs      RAM.bin CR3 ADDR

"dump" pauses the guest, writes its physical memory with QEMU's pmemsave and
resumes it; it also prints EIP / ESP / CR3 of the moment (CR3 of the process
of interest: sample it a few times while that process runs).  Everything else
works offline on the file:

  mods     the modules mapped in the process (PE headers found in memory)
  threads  every thread's stack as return addresses, innermost region last:
           TEBs are the pages whose word at +0x18 is their own address
           (stack base +4, limit +8, thread id +0x24); a stack word is listed
           only if a call instruction ends right before the address it names.
           A module's addresses are named by its nearest export, or - with
           --sym - by a Breakpad symbol file (Mozilla publishes one per build:
           https://symbols.mozilla.org/NAME.pdb/DEBUGID/NAME.sym).
  read     memory words at a virtual address
  cs       a CRITICAL_SECTION's fields (lock count, recursion, owner thread)

A stack listing is not a call chain: below the thread's real stack pointer
(which the dump does not have) lie return addresses of calls that returned
long ago.  Read it from the outermost frames inwards and trust a frame only
when its callers make sense.
"""
import bisect
import json
import mmap
import os
import re
import socket
import struct
import sys


class Ram:
    """virtual memory of one process over a physical memory image (x86, no PAE)"""

    def __init__(self, path, cr3):
        f = open(path, "rb")
        self.m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        self.pd = struct.unpack("<1024I", self.m[cr3 & ~0xfff:(cr3 & ~0xfff) + 4096])
        self.pt = {}

    def page(self, va):
        pde = self.pd[va >> 22]
        if not pde & 1:
            return None
        if pde & 0x80:
            return (pde & 0xffc00000) | (va & 0x3ff000)
        b = pde & ~0xfff
        if b not in self.pt:
            self.pt[b] = struct.unpack("<1024I", self.m[b:b + 4096]) if b + 4096 <= len(self.m) else (0,) * 1024
        pte = self.pt[b][(va >> 12) & 0x3ff]
        if pte & 1:
            return pte & ~0xfff
        if pte & 0x800 and not pte & 0x400:        # NT transition PTE: the page is still in memory
            return pte & ~0xfff
        return None

    def read(self, va, n):
        out = b""
        while n > 0:
            k = min(n, 0x1000 - (va & 0xfff))
            p = self.page(va)
            ok = p is not None and p + 0x1000 <= len(self.m)
            out += self.m[p + (va & 0xfff):p + (va & 0xfff) + k] if ok else b"\0" * k
            va += k
            n -= k
        return out


class Mods:
    def __init__(self, ram, syms=None):
        self.r = ram
        self.mods = []
        self.sym = {}
        for va in range(0x10000, 0x7fff0000, 0x10000):
            if ram.page(va) is None:
                continue
            h = ram.read(va, 0x40)
            if h[:2] != b"MZ":
                continue
            pe = struct.unpack_from("<I", h, 0x3c)[0]
            if pe > 0x800:
                continue
            nt = ram.read(va + pe, 0xf8)
            if nt[:4] != b"PE\0\0":
                continue
            size = struct.unpack_from("<I", nt, 0x50)[0]
            erva = struct.unpack_from("<I", nt, 0x78)[0]
            name, exps = "?", []
            if erva:
                ed = ram.read(va + erva, 40)
                nrva, _base, nf, nn, af, an, ao = struct.unpack_from("<IIIIIII", ed, 12)
                name = ram.read(va + nrva, 32).split(b"\0")[0].decode("latin1")
                if nn < 20000 and nf < 20000:
                    funcs = struct.unpack("<%dI" % nf, ram.read(va + af, 4 * nf))
                    names = struct.unpack("<%dI" % nn, ram.read(va + an, 4 * nn))
                    ords = struct.unpack("<%dH" % nn, ram.read(va + ao, 2 * nn))
                    for i in range(nn):
                        if ords[i] < len(funcs):
                            exps.append((funcs[ords[i]], ram.read(va + names[i], 64).split(b"\0")[0].decode("latin1")))
            exps.sort()
            self.mods.append((va, size, name, exps, [e[0] for e in exps]))
        for mod, path in (syms or {}).items():
            self.sym[mod.lower()] = load_sym(path)

    def find(self, a):
        for m in self.mods:
            if m[0] <= a < m[0] + m[1]:
                return m
        return None

    def name(self, a):
        m = self.find(a)
        if not m:
            return None
        b, _sz, nm, ex, keys = m
        t = self.sym.get(nm.lower())
        if t:
            i = bisect.bisect_right(t[0], a - b) - 1
            if i >= 0:
                s, n, fn = t[1][i]
                if (n and a - b < s + n) or (not n and a - b - s < 0x4000):
                    return "%s!%s+0x%x" % (nm, fn[:110], a - b - s)
            return "%s+0x%x" % (nm, a - b)
        k = bisect.bisect_right(keys, a - b) - 1
        if k >= 0:
            return "%s!%s+0x%x" % (nm, ex[k][1], a - b - ex[k][0])
        return "%s+0x%x" % (nm, a - b)

    def is_ret(self, a):
        if not self.find(a):
            return False
        c = self.r.read(a - 7, 7)
        if c[2] == 0xE8:
            return True
        return any(c[7 - k] == 0xFF and (c[7 - k + 1] >> 3) & 7 == 2 for k in (2, 3, 6, 7))


def load_sym(path):
    """FUNC / PUBLIC records of a Breakpad .sym file (plain or .gz), sorted by address"""
    import gzip
    import pickle
    cache = path + ".idx"
    if os.path.exists(cache) and os.path.getmtime(cache) >= os.path.getmtime(path):
        return pickle.load(open(cache, "rb"))
    a = []
    op = gzip.open if path.endswith(".gz") else open
    with op(path, "rt", errors="replace") as f:
        for l in f:
            if l.startswith("FUNC "):
                t = l.split(" ", 5) if l.startswith("FUNC m ") else [None] + l.split(" ", 4)
                a.append((int(t[2], 16), int(t[3], 16), t[5].strip()))
            elif l.startswith("PUBLIC "):
                t = l.split(" ", 4) if l.startswith("PUBLIC m ") else [None] + l.split(" ", 3)
                a.append((int(t[2], 16), 0, t[4].strip()))
    a.sort()
    r = ([x[0] for x in a], a)
    pickle.dump(r, open(cache, "wb"))
    return r


def qmp(sock):
    s = socket.socket(socket.AF_UNIX)
    s.connect(sock)
    f = s.makefile("rw")
    f.readline()

    def cmd(c, **a):
        f.write(json.dumps({"execute": c, "arguments": a}) + "\n")
        f.flush()
        while True:
            r = json.loads(f.readline())
            if "return" in r or "error" in r:
                return r.get("return")
    cmd("qmp_capabilities")
    return cmd


def main():
    a = sys.argv[1:]
    if len(a) < 3:
        print(__doc__)
        return 2
    if a[0] == "dump":
        cmd = qmp(a[1])
        size = (int(a[3]) if len(a) > 3 else 1024) << 20
        cmd("stop")
        cmd("pmemsave", val=0, size=size, filename=os.path.abspath(a[2]))
        r = cmd("human-monitor-command", **{"command-line": "info registers"})
        print(" ".join(re.search(k + r"=\S+", r).group(0) for k in ("EIP", "ESP", "CR3")))
        cmd("cont")
        return 0
    ram = Ram(a[1], int(a[2], 16))
    if a[0] == "read":
        addr, n = int(a[3], 16), int(a[4])
        w = struct.unpack("<%dI" % n, ram.read(addr, 4 * n))
        for i in range(0, n, 8):
            print("%08x: %s" % (addr + 4 * i, " ".join("%08x" % x for x in w[i:i + 8])))
        return 0
    if a[0] == "cs":
        c = struct.unpack("<6I", ram.read(int(a[3], 16), 24))
        print("DebugInfo=%08x LockCount=%d RecursionCount=%d OwningThread=%x LockSemaphore=%x" %
              (c[0], struct.unpack("<i", struct.pack("<I", c[1]))[0], c[2], c[3], c[4]))
        return 0
    syms, tail = {}, 120
    for i, x in enumerate(a):
        if x == "--sym":
            k, v = a[i + 1].split("=", 1)
            syms[k] = v
        if x == "--tail":
            tail = int(a[i + 1])
    M = Mods(ram, syms)
    if a[0] == "mods":
        for b, sz, nm, ex, _ in M.mods:
            print("%08x %08x %s (%d exports)" % (b, sz, nm, len(ex)))
        return 0
    if a[0] == "threads":
        for teb in range(0x7ff00000, 0x7fff0000, 0x1000):
            if ram.page(teb) is None:
                continue
            t = struct.unpack("<12I", ram.read(teb, 48))
            if t[6] != teb:
                continue
            lim, base = t[2], t[1]
            lo = max(lim, base - 0x40000)
            while lo < base and ram.page(lo) is None:
                lo += 0x1000
            print("=== thread %x  TEB %08x  stack %08x-%08x" % (t[9], teb, lim, base))
            d = ram.read(lo, base - lo)
            rows = []
            for i in range(0, len(d) - 3, 4):
                v = struct.unpack_from("<I", d, i)[0]
                if 0x10000 <= v < 0x7fff0000 and M.is_ret(v):
                    rows.append("  %08x: %08x %s" % (lo + i, v, (M.name(v) or "")[:150]))
            print("\n".join(rows[-tail:]))
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
