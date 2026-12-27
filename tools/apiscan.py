#!/usr/bin/env python3
"""apiscan.py - which Windows functions do today's programs need, and which of
them do the old systems and RetroExtender not have?

by the Retro Driver Consortium (initial development: ages2001)

    apiscan.py scan [--id ID --name N --version V --kind K --url U --sha256 H] PATH...
                                     unpack (archives, installers), read every
                                     executable image, merge into the data file
    apiscan.py fetch [ID...]         the programs of catalog/corpus.lst: download,
                                     check, scan, merge, delete again
    apiscan.py rank [--sys nt31] [--arch x86] [--top N] [--state none,stub] [--kind sdlp] [--dll D]
                                     what is missing, by number of programs
    apiscan.py summary [--arch x86]  numbers for every system
    apiscan.py dlls [--sys nt31]     whole DLLs that are missing
    apiscan.py show ID|FUNCTION|DLL  a program's needs / who needs a function
    apiscan.py gaps ID... [--ways sdlp]
                                     some programs side by side: what is missing on which systems
    apiscan.py classes [--top N]     COM classes and Windows Runtime classes by number of programs
    apiscan.py table                 the table of programs for docs/CORPUS.md
    apiscan.py winapi WINESRC        build tools/winapi.gz (names of today's Windows API)

The data file (catalog/CORPUS.TXT) holds names only, no program code: for each
executable image of a program the functions it imports (s = bound when it
loads, d = delay-loaded), the ones it looks up at run time (l) and a .NET
program's P/Invoke names (p), and the COM and Windows Runtime classes it names.

"Looked up" means: the image imports GetProcAddress, holds the name of a
function of a known Windows DLL as a string that its code or data refers to,
holds the name of that DLL too, and does not import the function.

    needs: python3 with numpy; for fetch / scan of archives also 7zz (or 7z),
    innoextract, msiextract, upx, curl.   Downloads are untrusted data: this
    script only reads them.
"""
import argparse
import collections
import datetime
import gzip
import hashlib
import json
import mmap
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
DATA = os.path.join(ROOT, "catalog", "CORPUS.TXT")
LIST = os.path.join(ROOT, "catalog", "corpus.lst")
WINAPI = os.path.join(HERE, "winapi.gz")
OSEXP = os.path.join(HERE, "osexp")
SYSTEMS = ["nt31", "nt35", "nt351", "nt4", "w95", "w98", "w2k", "xp"]
SYSNAME = {"nt31": "NT 3.1", "nt35": "NT 3.5", "nt351": "NT 3.51", "nt4": "NT 4.0", "w95": "95", "w98": "98", "w2k": "2000", "xp": "XP"}
MACH = {0x14C: "x86", 0x8664: "x64", 0xAA64: "arm64", 0x1C4: "arm", 0x1C0: "arm", 0x200: "ia64"}
CRT = re.compile(r"^(msvcr|msvcp|vcruntime|ucrtbase|mfc|atl\d|concrt|vccorlib|vcomp|vcamp|msvcirt|crtdll|api-ms-win-crt-)", re.I)
DIG = "0123456789abcdefghijklmnopqrstuvwxyz"


def b36(n):
    s = ""
    while True:
        n, r = divmod(n, 36)
        s = DIG[r] + s
        if not n:
            return s


# ---------------------------------------------------------------------------
# executable images
# ---------------------------------------------------------------------------
class NotPE(Exception):
    pass


class Map(mmap.mmap):
    """a file as bytes, without reading it (an installer can have a gigabyte)"""

    def __new__(cls, f):
        with open(f, "rb") as fh:
            return super().__new__(cls, fh.fileno(), 0, access=mmap.ACCESS_READ)

    def index(self, x, a=0):
        r = self.find(x, a)
        if r < 0:
            raise ValueError("not found")
        return r


class Image:
    """the parts of a PE file this script needs, read by hand: import tables,
    delay imports, .NET P/Invoke names, sections"""

    def __init__(self, data):
        self.d = d = data
        if len(d) < 0x100 or d[:2] != b"MZ":
            raise NotPE
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        if pe + 0x100 > len(d) or d[pe:pe + 4] != b"PE\0\0":
            raise NotPE
        self.machine, n = struct.unpack_from("<HH", d, pe + 4)
        self.stamp = struct.unpack_from("<I", d, pe + 8)[0]
        osz, self.chars = struct.unpack_from("<HH", d, pe + 20)
        o = pe + 24
        magic = struct.unpack_from("<H", d, o)[0]
        if magic not in (0x10B, 0x20B):
            raise NotPE
        self.wide = magic == 0x20B
        self.entry = struct.unpack_from("<I", d, o + 16)[0]
        self.base = struct.unpack_from("<Q" if self.wide else "<I", d, o + (24 if self.wide else 28))[0]
        self.subver = struct.unpack_from("<HH", d, o + 48)
        self.subsys = struct.unpack_from("<H", d, o + 68)[0]
        nd = struct.unpack_from("<I", d, o + (108 if self.wide else 92))[0]
        p = o + (112 if self.wide else 96)
        self.dirs = [struct.unpack_from("<II", d, p + 8 * i) for i in range(min(nd, 16)) if p + 8 * i + 8 <= len(d)]
        self.dirs += [(0, 0)] * (16 - len(self.dirs))
        self.sec = []
        for i in range(min(n, 96)):
            s = o + osz + 40 * i
            if s + 40 > len(d):
                break
            vs, va, rs, ra = struct.unpack_from("<IIII", d, s + 8)
            self.sec.append((va, max(vs, rs), ra, rs, struct.unpack_from("<I", d, s + 36)[0], d[s:s + 8].rstrip(b"\0")))

    def off(self, rva):
        for va, vs, ra, rs, _, _ in self.sec:
            if va <= rva < va + vs:
                k = rva - va
                return ra + k if k < rs else None
        return rva if self.sec and rva < self.sec[0][0] else None

    def rva(self, off):
        for va, _, ra, rs, _, _ in self.sec:
            if ra <= off < ra + rs:
                return off - ra + va
        return None

    def cstr(self, rva, mx=512):
        o = self.off(rva)
        if o is None:
            return None
        e = self.d.find(b"\0", o, o + mx)
        return self.d[o:e].decode("latin1") if e >= 0 else None

    def thunks(self, rva, sub=0):
        out, o = [], self.off(rva)
        if o is None:
            return out
        sz, flag = (8, 1 << 63) if self.wide else (4, 1 << 31)
        fm = "<Q" if self.wide else "<I"
        for _ in range(20000):
            if o + sz > len(self.d):
                break
            v = struct.unpack_from(fm, self.d, o)[0]
            if not v:
                break
            if v & flag:
                out.append("#%d" % (v & 0xFFFF))
            else:
                r = (v & 0x7FFFFFFF) - sub if sub else v & 0x7FFFFFFF
                s = self.cstr(r + 2) if r > 0 else None
                if s is None:
                    return out
                q = self.off(r + 2)
                self.names.add(q)
                out.append(s)
            o += sz
        return out

    def imports(self):
        """[(dll, [name or #ordinal])], bound when the image loads"""
        self.names = getattr(self, "names", set())
        res, (rva, _) = [], self.dirs[1]
        o = self.off(rva) if rva else None
        while o is not None and o + 20 <= len(self.d):
            ot, _, _, nm, ft = struct.unpack_from("<IIIII", self.d, o)
            if not nm and not ft:
                break
            dll = self.cstr(nm)
            if not dll:
                break
            q = self.off(ot) if ot else None
            t = self.thunks(ot) if q is not None else []
            res.append((dll.lower(), t or self.thunks(ft)))
            o += 20
        return res

    def delays(self):
        self.names = getattr(self, "names", set())
        res, (rva, _) = [], self.dirs[13]
        o = self.off(rva) if rva else None
        while o is not None and o + 32 <= len(self.d):
            at, nm, _, _, it = struct.unpack_from("<IIIII", self.d, o)
            if not nm:
                break
            sub = 0 if at & 1 or self.wide else self.base        # Visual C++ 6: addresses, not RVAs
            dll = self.cstr(nm - sub)
            if not dll:
                break
            res.append((dll.lower(), self.thunks(it - sub, sub)))
            o += 32
        return res

    def exports(self):
        rva, sz = self.dirs[0]
        o = self.off(rva) if rva else None
        out = set()
        if o is None or o + 40 > len(self.d):
            return out
        base, nf, nn, af, an, ao = struct.unpack_from("<IIIIII", self.d, o + 16)
        a = self.off(an) if nn else None
        for k in range(min(nn, 200000)):
            if a is None or a + 4 * k + 4 > len(self.d):
                break
            s = self.cstr(struct.unpack_from("<I", self.d, a + 4 * k)[0], 4096)
            if s:
                out.add(s)
        f = self.off(af) if nf else None
        for k in range(min(nf, 65536)):
            if f is None or f + 4 * k + 4 > len(self.d):
                break
            if struct.unpack_from("<I", self.d, f + 4 * k)[0]:
                out.add("#%d" % (base + k))
        return out

    # ---- .NET: the names of [DllImport] functions ------------------------
    def pinvoke(self):
        """[(dll, function)] of the metadata's ImplMap table"""
        rva, _ = self.dirs[14]
        o = self.off(rva) if rva else None
        if o is None or o + 16 > len(self.d):
            return []
        m = self.off(struct.unpack_from("<I", self.d, o + 8)[0])
        if m is None or self.d[m:m + 4] != b"BSJB":
            return []
        d = self.d
        vl = struct.unpack_from("<I", d, m + 12)[0]
        p = m + 16 + vl
        ns = struct.unpack_from("<H", d, p + 2)[0]
        p += 4
        st = {}
        for _ in range(ns):
            a, s = struct.unpack_from("<II", d, p)
            e = d.index(b"\0", p + 8)
            st[d[p + 8:e]] = (m + a, s)
            p = p + 8 + ((e - p - 8) // 4 + 1) * 4
        tn = st.get(b"#~") or st.get(b"#-")
        ss = st.get(b"#Strings")
        if not tn or not ss:
            return []
        t = tn[0]
        heap = d[t + 6]
        valid = struct.unpack_from("<Q", d, t + 8)[0]
        rows, p = [0] * 64, t + 24
        for i in range(64):
            if valid >> i & 1:
                rows[i] = struct.unpack_from("<I", d, p)[0]
                p += 4
        if heap & 0x40:
            p += 4
        S, G, B = (4 if heap & 1 else 2), (4 if heap & 2 else 2), (4 if heap & 4 else 2)

        def ix(*tb):
            return 4 if max(rows[x] for x in tb) >= 65536 else 2

        def cx(bits, *tb):
            return 4 if max(rows[x] for x in tb if x < 64) >= 1 << (16 - bits) else 2
        typedeforref, hasconst = cx(2, 2, 1, 27), cx(2, 4, 8, 23)
        hasattr_ = cx(5, 6, 4, 1, 2, 8, 9, 10, 0, 14, 23, 20, 17, 26, 27, 32, 35, 38, 39, 40, 42, 44, 43)
        size = {0: 2 + S + 3 * G, 1: cx(2, 0, 26, 35, 1) + 2 * S, 2: 4 + 2 * S + typedeforref + ix(4) + ix(6), 3: ix(4), 4: 2 + S + B, 5: ix(6),
                6: 8 + S + B + ix(8), 7: ix(8), 8: 4 + S, 9: ix(2) + typedeforref, 10: cx(3, 2, 1, 26, 6, 27) + S + B, 11: 2 + hasconst + B,
                12: hasattr_ + cx(3, 6, 10) + B, 13: cx(1, 4, 8) + B, 14: 2 + cx(2, 2, 6, 32) + B, 15: 6 + ix(2), 16: 4 + ix(4), 17: B,
                18: ix(2) + ix(20), 19: ix(20), 20: 2 + S + typedeforref, 21: ix(2) + ix(23), 22: ix(23), 23: 2 + S + B,
                24: 2 + ix(6) + cx(1, 20, 23), 25: ix(2) + 2 * cx(1, 6, 10), 26: S, 27: B, 28: 2 + cx(1, 4, 6) + S + ix(26)}
        for i in range(28):
            if rows[i]:
                p += rows[i] * size[i]
        mr = p - rows[27] * size[27] - rows[26] * size[26] if rows[27] else p - rows[26] * size[26]

        def rd(q, n):
            return struct.unpack_from("<I" if n == 4 else "<H", d, q)[0]

        def sx(i):
            e = d.find(b"\0", ss[0] + i, ss[0] + i + 512)
            return d[ss[0] + i:e].decode("latin1")
        mf, res = cx(1, 4, 6), []
        for k in range(rows[28]):
            q = p + k * size[28]
            fl = rd(q, 2)
            nm = sx(rd(q + 2 + mf, S))
            r = rd(q + 2 + mf + S, ix(26))
            dl = sx(rd(mr + (r - 1) * S, S)).lower() if 0 < r <= rows[26] else ""
            if dl and "." not in dl.rsplit("/", 1)[-1]:
                dl += ".dll"
            res.append((dl, nm, fl))
        return res


# ---------------------------------------------------------------------------
# names of the Windows API
# ---------------------------------------------------------------------------
class Api:
    """tools/winapi.gz (today's Windows, from Wine's .spec files and mingw-w64's
    import libraries) and tools/osexp/*.gz (the old systems themselves)"""

    def __init__(self, modern=True):
        self.dll, self.sets, self.ords, self.guid = {}, {}, {}, {}
        self.old = {}
        for o in SYSTEMS:
            f = os.path.join(OSEXP, o + ".gz")
            if not os.path.exists(f):
                continue
            t = self.old[o] = {}
            for l in gzip.open(f, "rt"):
                p = l.split()
                if not p:
                    continue
                ex = t[p[0].lower()] = set()
                for x in p[1:]:
                    if x[0] == "#":
                        a, _, b = x.partition("=")
                        ex.add(a)
                        if b:
                            self.ords[(p[0].lower(), a)] = b      # (the newest system's name stands)
                    else:
                        ex.add(x)
        if modern and os.path.exists(WINAPI):
            for l in gzip.open(WINAPI, "rt"):
                p = l.split()
                if l[0] == ";":
                    continue
                if l[0] == "=":
                    self.sets[p[0][1:]] = p[1]
                elif l[0] == "!":
                    self.guid[p[0][1:]] = p[1]
                elif p:
                    ex = self.dll.setdefault(p[0], set())
                    for x in p[1:]:
                        if x[0] == "#":
                            a, _, b = x.partition("=")
                            ex.add(a)
                            self.ords.setdefault((p[0], a), b)
                        else:
                            ex.add(x)
        self.setkeys = {}
        for k, v in self.sets.items():
            self.setkeys.setdefault(re.sub(r"-l\d.*$", "", k), v)
        self.where = {}                                          # name -> DLLs that export it
        for t in [self.dll] + list(self.old.values()):
            for dl, ex in t.items():
                for x in ex:
                    if x[0] != "#":
                        self.where.setdefault(x, set()).add(dl)

    def is_sys(self, dll):
        return dll in self.dll or dll.startswith(("api-ms-win-", "ext-ms-")) or dll in self.old.get("w2k", ()) or dll in self.old.get("xp", ()) \
            or dll in self.old.get("w98", ()) or dll in self.old.get("nt4", ())

    ORDER = ["kernel32.dll", "advapi32.dll", "user32.dll", "gdi32.dll", "shell32.dll", "ole32.dll", "oleaut32.dll", "shlwapi.dll", "version.dll", "ntdll.dll",
             "userenv.dll", "setupapi.dll", "rpcrt4.dll", "secur32.dll", "winmm.dll", "ws2_32.dll", "psapi.dll", "combase.dll", "shcore.dll", "kernelbase.dll"]

    def canon(self, dll, fn):
        """the DLL a programmer's reference names for the function"""
        if dll.startswith(("api-ms-win-", "ext-ms-")):
            if dll.startswith("api-ms-win-crt-"):
                return "ucrtbase.dll"
            k = dll[:-4] if dll.endswith(".dll") else dll
            dll = self.sets.get(k) or self.setkeys.get(re.sub(r"-l\d.*$", "", k)) or dll
        if dll in ("kernelbase.dll", "combase.dll", "shcore.dll", "sechost.dll", "cryptsp.dll", "cryptbase.dll", "wsock32.dll", "sspicli.dll", "gdi32full.dll", "win32u.dll",
                   "psapi.dll", "msvcp_win.dll", "cfgmgr32.dll", "devobj.dll", "profapi.dll", "security.dll"):
            w = self.where.get(fn, ())
            if fn.startswith("Reg") and "advapi32.dll" in w:
                return "advapi32.dll"
            for x in self.ORDER:
                if x in w:
                    return x
        return dll

    def name(self, dll, fn):
        """an import by number, by its name where one is known"""
        if fn[0] == "#":
            return self.ords.get((dll, fn)) or (self.ords.get(("ws2_32.dll", fn)) if dll == "wsock32.dll" and fn not in ("#10", "#11", "#12") else None) or fn
        return fn


def build_winapi(wine, mingw="/usr/i686-w64-mingw32/lib"):
    names, sets, ords = {}, {}, {}
    for d in sorted(os.listdir(os.path.join(wine, "dlls"))):
        for f in sorted(os.listdir(os.path.join(wine, "dlls", d))) if os.path.isdir(os.path.join(wine, "dlls", d)) else ():
            if not f.endswith(".spec") or f.endswith("16.spec") or ".dll16" in d or ".drv16" in d or ".exe16" in d:
                continue
            dll = f[:-5].lower()
            if "." not in dll:
                dll += ".dll"
            ex = names.setdefault(dll, set())
            for l in open(os.path.join(wine, "dlls", d, f), encoding="latin1"):
                l = l.strip()
                m = re.match(r"apiset (\S+) = (\S+)", l)
                if m:
                    sets[m[1].lower()] = m[2].lower()
                    continue
                m = re.match(r"(?:# *)?(@|\d+)\s+(stdcall|cdecl|stub|varargs|thiscall|fastcall|extern|equate)\s+((?:-\S+\s+)*)([A-Za-z_?@$][^\s(]*)", l)
                if not m or m[4] == "@" or m[4].lower().startswith(("wine_", "__wine")):
                    continue
                if m[1] != "@":
                    ex.add("#%s=%s" % (m[1], m[4]))
                if "-noname" not in m[3]:
                    ex.add(m[4])
    libs = [f for f in sorted(os.listdir(mingw)) if f.endswith(".a")] if os.path.isdir(mingw) else []
    for f in libs:
        r = subprocess.run(["i686-w64-mingw32-dlltool", "-I", os.path.join(mingw, f)], capture_output=True, text=True)
        dl = r.stdout.split()
        if r.returncode or len(dl) != 1:
            continue
        dl = dl[0].lower()
        out = subprocess.run(["i686-w64-mingw32-nm", os.path.join(mingw, f)], capture_output=True, text=True).stdout
        ex = names.setdefault(dl, set())
        for m in re.finditer(r" [IDT] __imp__([A-Za-z_][A-Za-z0-9_]*?)(@\d+)?$", out, re.M):
            ex.add(m[1])
    guids = {}
    inc = [os.path.join(wine, "include"), os.path.join(os.path.dirname(mingw), "include")]
    for i in inc:
        for f in sorted(os.listdir(i)) if os.path.isdir(i) else ():
            if not f.endswith((".idl", ".h")):
                continue
            t = open(os.path.join(i, f), encoding="latin1").read()
            for m in re.finditer(r"(?:DEFINE_GUID|OUR_GUID_ENTRY|DEFINE_CLSID|DEFINE_OLEGUID)\s*\(\s*(CLSID_\w+)\s*,([^)]*)\)", t):
                a = re.findall(r"0x[0-9a-fA-F]+", m[2])
                if len(a) == 11:
                    v = [int(x, 16) for x in a]
                    guids.setdefault("%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X" % tuple(v), m[1][6:])
            for m in re.finditer(r"\[([^\]]*uuid\s*\(\s*([0-9a-fA-F-]{36})\s*\)[^\]]*)\]\s*coclass\s+(\w+)", t):
                guids.setdefault(m[2].upper(), m[3])
            for m in re.finditer(r"class DECLSPEC_UUID\(\"([0-9a-fA-F-]{36})\"\)\s*(\w+)", t):
                guids.setdefault(m[1].upper(), m[2])
    with gzip.GzipFile(WINAPI, "wb", mtime=0) as fh:
        w = lambda s: fh.write((s + "\n").encode())
        w("; names of today's Windows API: DLL exports, API sets (=), COM classes (!) - tools/apiscan.py winapi")
        for k in sorted(sets):
            w("=%s %s" % (k, sets[k]))
        for k in sorted(names):
            if names[k]:
                w(k + " " + " ".join(sorted(names[k])))
        for k in sorted(guids):
            w("!%s %s" % (k, guids[k]))
    print("winapi.gz: %d DLLs, %d names, %d API sets, %d classes, %d KB" % (len(names), len(set().union(*names.values())), len(sets), len(guids), os.path.getsize(WINAPI) >> 10))


# ---------------------------------------------------------------------------
# what an image looks up at run time
# ---------------------------------------------------------------------------
IDENT = re.compile(rb"(?<![A-Za-z0-9_?@$.])([A-Za-z_][A-Za-z0-9_]{3,70})\0")


PIECE = 16 << 20                                                 # big images are looked at in pieces: memory


def refs(img, vas):
    """which of the addresses does the image's code or data refer to"""
    import numpy as np
    if not vas:
        return set()
    d = img.d
    want = np.array(sorted(vas), dtype=np.uint64)
    lo, hi = int(want[0]), int(want[-1])
    hit = set()
    if not img.wide:
        for k in range(4):
            n = (len(d) - k) // 4
            for at in range(0, n, PIECE // 4):
                a = np.frombuffer(d, dtype="<u4", count=min(PIECE // 4, n - at), offset=k + 4 * at)
                m = a[(a >= lo) & (a <= hi)]
                if len(m):
                    hit.update(np.intersect1d(np.unique(m).astype(np.uint64), want).tolist())
        return hit
    n = len(d) // 8
    for at in range(0, n, PIECE // 8):                           # tables of pointers
        a = np.frombuffer(d, dtype="<u8", count=min(PIECE // 8, n - at), offset=8 * at)
        m = a[(a >= lo) & (a <= hi)]
        if len(m):
            hit.update(np.intersect1d(np.unique(m), want).tolist())
    for va, vs, ra, rs, ch, _ in img.sec:                        # lea reg,[rip+x]
        if not ch & 0x20000000 or not rs:
            continue
        end = min(rs, len(d) - ra)
        for at in range(0, end, PIECE):
            b = np.frombuffer(d, dtype=np.uint8, count=min(PIECE + 8, end - at), offset=ra + at)
            if len(b) < 16:
                continue
            i = np.nonzero((b[1:-6] == 0x8D) & ((b[2:-5] & 0xC7) == 0x05) & ((b[:-7] & 0xFB) == 0x48))[0]
            if not len(i):
                continue
            r = b[i + 3].astype(np.int64) | b[i + 4].astype(np.int64) << 8 | b[i + 5].astype(np.int64) << 16 | b[i + 6].astype(np.int8).astype(np.int64) << 24
            t = (img.base + va + at + i.astype(np.int64) + 7 + r).astype(np.int64)
            t = t[(t >= lo) & (t <= hi)].astype(np.uint64)
            if len(t):
                hit.update(np.intersect1d(np.unique(t), want).tolist())
    return hit


def looked_up(img, api, imported, own):
    """names of functions of known DLLs the image holds as strings and refers to"""
    d, cand, wb = img.d, {}, getattr(api, "_wb", None)
    if wb is None:
        wb = api._wb = {x.encode(): x for x in api.where}
    for m in IDENT.finditer(d):
        s = wb.get(m[1])
        if s and s not in imported and s not in own and m.start(1) not in img.names:
            cand.setdefault(s, []).append(m.start(1))
    # Go: strings without an end mark, {address, length} pairs in the data
    go = b"Go build ID" in d[:0x2000] or d.find(b"\xff Go buildinf:") >= 0 or d.find(b"runtime.goexit") >= 0
    out = set()
    if cand:
        va = {}
        for s, lst in cand.items():                              # (a name may stand in the file more than once)
            for o in lst:
                r = img.rva(o)
                if r is not None:
                    va[img.base + r] = s
        for v in refs(img, set(va)):
            out.add(va[v])
    if go:
        out |= go_names(img, api, imported)
    names, seen = set(), {}
    base = [(x, x[:-4].encode() + b"\0", x[:-4].encode("utf-16-le") + b"\0\0") for x in api.ORDER]
    for at in range(0, len(d), PIECE):
        low = d[at:at + PIECE + 200].lower()
        names |= dll_names(low)
        for x, a, w in base:
            if x not in names and (low.find(a) >= 0 or low.find(w) >= 0):
                names.add(x)

    def has(dll):
        return dll in names
    res = set()
    for s in out:
        w = api.where[s]
        dl = [x for x in api.ORDER if x in w and has(x)] or sorted(x for x in w if has(x) and not CRT.match(x))
        if dl:
            res.add((dl[0], s))
        elif go:
            res.add((next((x for x in api.ORDER if x in w), sorted(w)[0]), s))
    return res


NAMECH = frozenset(b"abcdefghijklmnopqrstuvwxyz0123456789_-+.")


def dll_names(low):
    """every "name.dll" in the image, in either character size (low: in small letters)"""
    res = set()
    for m in re.finditer(rb"\.(?:dll|drv|ocx|cpl)", low):
        j = k = m.start()
        while j > 0 and k - j < 80 and low[j - 1] in NAMECH:
            j -= 1
        res.add(low[j:m.end()].decode())
    for m in re.finditer(rb"\.\0(?:d\0l\0l|d\0r\0v|o\0c\0x|c\0p\0l)\0", low):
        j = k = m.start()
        while j > 1 and k - j < 160 and low[j - 1] == 0 and low[j - 2] in NAMECH:
            j -= 2
        res.add(low[j:m.end()].decode("utf-16-le", "replace"))
    return res


def go_names(img, api, imported):
    import numpy as np
    d, sz, out = img.d, 8 if img.wide else 4, set()
    n = len(d) // sz
    a = np.frombuffer(d, dtype="<u%d" % sz, count=n)
    lo = img.base + img.sec[0][0]
    hi = img.base + max(s[0] + s[1] for s in img.sec)
    i = np.nonzero((a[:-1] >= lo) & (a[:-1] < hi) & (a[1:] >= 4) & (a[1:] <= 60))[0]
    for k in i.tolist():
        o = img.off(int(a[k]) - img.base)
        if o is None:
            continue
        s = d[o:o + int(a[k + 1])]
        if s.isascii():
            s = s.decode()
            if s in api.where and s not in imported:
                out.add(s)
    return out


def classes(img, api):
    """COM classes (their ids as constants) and Windows Runtime class names"""
    d, res = img.d, set()
    g = getattr(api, "_gb", None)
    if g is None:
        g = api._gb = {}
        for k, n in api.guid.items():
            p = k.split("-")
            g[struct.pack("<IHH", int(p[0], 16), int(p[1], 16), int(p[2], 16)) + bytes.fromhex(p[3] + p[4])] = n
        # by the bytes 4-7 (Data2, Data3) first: one pass over the image
        api._g4 = {k[4:8] for k in g}
    import numpy as np
    lo, hi = np.zeros(65536, dtype=bool), np.zeros(65536, dtype=bool)
    for k in api._g4:
        a, b = struct.unpack("<HH", k)
        lo[a] = hi[b] = True
    for k in range(0, 4):
        n = (len(d) - k) // 4
        if n < 4:
            break
        for at in range(0, n, PIECE // 4):
            a = np.frombuffer(d, dtype="<u2", count=min(PIECE // 4, n - at) * 2, offset=k + 4 * at)
            idx = np.nonzero(lo[a[0::2]] & hi[a[1::2]])[0]
            for i in (idx.tolist() if len(idx) < 400000 else ()):
                o = k + 4 * (at + i) - 4
                if o >= 0:
                    nm = g.get(bytes(d[o:o + 16]))
                    if nm:
                        res.add("{" + nm + "}")
        if len(d) > 60 << 20:
            break                                                # (constants of big images are aligned)
    for m in re.finditer(rb"W\0i\0n\0d\0o\0w\0s\0\.\0(?:[A-Za-z0-9]\0){2,40}(?:\.\0(?:[A-Za-z0-9]\0){2,60}){1,6}\0\0", d):
        s = m[0].decode("utf-16-le").rstrip("\0")
        if re.fullmatch(r"Windows(\.[A-Z][A-Za-z0-9]+){2,}", s):
            res.add(s)
    return res


# ---------------------------------------------------------------------------
# the data file
# ---------------------------------------------------------------------------
class Prog:
    def __init__(self, **k):
        self.id = self.name = self.version = self.kind = self.url = self.sha = self.date = ""
        self.arch = ""
        self.size = 0
        self.images = []                 # (name, arch, subver, flags, {kind: set((dll, fn))}, classes, other dlls, own dlls bound at load)
        self.__dict__.update(k)


class Corpus:
    def __init__(self, path=DATA):
        self.path, self.progs = path, collections.OrderedDict()
        self.fn = {}                                             # dll -> [names], numbered
        if os.path.exists(path):
            self.load()

    def load(self):
        prog = img = None
        cols = {}
        for l in open(self.path, encoding="utf-8"):
            l = l.rstrip("\n")
            if not l or l[0] == ";":
                continue
            t, _, r = l.partition(" ")
            if t == "F":
                p = r.split(" ")
                self.fn[p[0]] = p[1:]
            elif t == "P":
                p = r.split("|")
                prog = Prog(id=p[0], name=p[1], version=p[2], arch=p[3], kind=p[4], url=p[5], sha=p[6], date=p[7], size=int(p[8] or 0))
                self.progs[prog.id] = prog
            elif t == "I":
                p = r.split("|")
                img = (p[0], p[1], p[2], p[3], {k: set() for k in "sdlp"}, set(), set(), set())
                prog.images.append(img)
            elif t in ("s", "d", "l", "p"):
                for x in r.split(" "):
                    dl, _, v = x.partition("=")
                    names, i = self.fn[dl], -1
                    for y in v.split(","):
                        a, _, b = y.partition("*")               # delta, or delta*count for a run of neighbours
                        for _ in range(int(b, 36) if b else 1):
                            i += int(a, 36)
                            img[4][t].add((dl, names[i]))
            elif t == "c":
                img[5].update(r.split(" "))
            elif t == "o":
                img[6].update(r.split(" "))
            elif t == "n":
                img[7].update(r.split(" "))
        return cols

    def save(self):
        for p in self.progs.values():                            # new names go to the end of their DLL's list
            for im in p.images:
                for k in "sdlp":
                    for dl, n in im[4][k]:
                        self.fn.setdefault(dl, [])
        want = {dl: set() for dl in self.fn}
        for p in self.progs.values():
            for im in p.images:
                for k in "sdlp":
                    for dl, n in im[4][k]:
                        want[dl].add(n)
        num = {}
        for dl in sorted(self.fn):
            cur = [n for n in self.fn[dl] if n in want[dl]]
            have = set(cur)
            cur += sorted(want[dl] - have)
            self.fn[dl] = cur
            num[dl] = {n: i for i, n in enumerate(cur)}
        out = ["; RetroExtender: what freely distributed Windows programs import - names only.",
               "; Written by tools/apiscan.py (see there).  F: functions of a DLL, numbered from 0.",
               "; P: program (id|name|version|machine|kind|source|SHA-256 of the download|date|bytes).",
               "; I: one of its executable images (name|machine|subsystem version|flags); then its functions,",
               ";    s bound at load, d delay-loaded, l looked up at run time, p .NET P/Invoke: DLL=numbers in",
               ";    base 36, each the distance from the one before (x*n: n times); c classes; o DLLs of others that",
               ";    are not in the package, n the program's own DLLs it is bound to.",
               "; Flags: D DLL, C console, G windows, N native, T thread-local storage, M .NET, U was packed with UPX, g GetProcAddress."]
        for dl in sorted(self.fn):
            if self.fn[dl]:
                out.append("F %s %s" % (dl, " ".join(self.fn[dl])))
        for p in self.progs.values():
            out.append("P " + "|".join(str(x).replace("|", "/") for x in (p.id, p.name, p.version, p.arch, p.kind, p.url, p.sha, p.date, p.size)))
            for im in p.images:
                out.append("I " + "|".join((im[0], im[1], im[2], im[3])))
                for k in "sdlp":
                    by = {}
                    for dl, n in im[4][k]:
                        by.setdefault(dl, []).append(num[dl][n])
                    if by:
                        w = []
                        for dl in sorted(by):
                            last, r = -1, []
                            for i in sorted(by[dl]):
                                r.append(i - last)
                                last = i
                            s, i = [], 0
                            while i < len(r):
                                j = i
                                while j < len(r) and r[j] == r[i]:
                                    j += 1
                                s += [b36(r[i]) + "*" + b36(j - i)] if j - i > 2 else [b36(r[i])] * (j - i)
                                i = j
                            w.append(dl + "=" + ",".join(s))
                        out.append(k + " " + " ".join(w))
                if im[5]:
                    out.append("c " + " ".join(sorted(im[5])))
                if im[6]:
                    out.append("o " + " ".join(sorted(im[6])))
                if im[7]:
                    out.append("n " + " ".join(sorted(im[7])))
        t = self.path + ".tmp"
        with open(t, "w", encoding="utf-8", newline="\n") as fh:
            fh.write("\n".join(out) + "\n")
        os.replace(t, self.path)


# ---------------------------------------------------------------------------
# unpacking
# ---------------------------------------------------------------------------
def tool(*names):
    for n in names:
        if n and (os.path.sep in n and os.path.exists(n) or shutil.which(n)):
            return n
    return None


SEVEN = tool(os.environ.get("SEVENZIP", ""), "7zz", "7z")
ARC = re.compile(r"\.(zip|7z|rar|cab|msi|msix|appx|nupkg|whl|jar|tar|tgz|tbz2|tbz|txz|gz|bz2|xz|zst|rpm|deb|iso|exe|vsix|xpi|love|conda|msixbundle|appxbundle|msp|img|001)$", re.I)


def run(cmd, **k):
    return subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **k)


def kind_of(f):
    with open(f, "rb") as fh:
        h = fh.read(0x40)
        if h[:2] == b"MZ" and len(h) == 0x40:
            pe = struct.unpack_from("<I", h, 0x3C)[0]
            fh.seek(pe)
            return "pe" if fh.read(4) == b"PE\0\0" else "mz"
    if h[:4] == b"PK\3\4":
        return "zip"
    if h[:6] == b"7z\xbc\xaf\x27\x1c":
        return "7z"
    if h[:4] == b"MSCF":
        return "cab"
    if h[:8] == b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1":
        return "msi"
    if h[:4] in (b"\x28\xb5\x2f\xfd",) or h[:3] == b"BZh" or h[:2] == b"\x1f\x8b" or h[:6] == b"\xfd7zXZ\0":
        return "stream"
    if h[:4] == b"\xed\xab\xee\xdb" or h[:7] == b"!<arch>" or h[:4] == b"Rar!":
        return "arc"
    return ""


def wants(name):
    """a file of an archive worth unpacking: an image, or something that may hold one"""
    return True


def unpack(f, out, depth=0, log=None):
    """everything f holds, into out; False when it is not an archive"""
    k = kind_of(f)
    os.makedirs(out, exist_ok=True)
    said = log or (lambda *a: None)
    if k == "msi":
        r = run(["msiextract", "-C", out, f]) if tool("msiextract") else None
        if (r is None or r.returncode or not any(fs for _, _, fs in os.walk(out))) and SEVEN:
            r = run([SEVEN, "x", "-mmt=1", "-y", "-bso0", "-bsp0", "-o" + out, f])
        return True
    if k in ("zip", "7z", "cab", "arc", "stream"):
        r = run([SEVEN, "x", "-mmt=1", "-y", "-bso0", "-bsp0", "-o" + out, "-p-", f])
        if r.returncode > 1:
            said("7z: %s: %s" % (os.path.basename(f), r.stdout.decode("latin1").strip().split("\n")[-1][:200]))
        if k == "stream":                                        # .tar inside
            for x in os.listdir(out):
                p = os.path.join(out, x)
                if os.path.isfile(p) and (x.endswith(".tar") or run([SEVEN, "l", p]).stdout.find(b"Type = tar") >= 0):
                    run([SEVEN, "x", "-mmt=1", "-y", "-bso0", "-bsp0", "-o" + out, p])
                    os.unlink(p)
        if k == "arc":                                           # rpm: cpio inside; deb: data.tar.*
            for x in os.listdir(out):
                p = os.path.join(out, x)
                if os.path.isfile(p) and (x.endswith((".cpio", ".tar")) or x.startswith("data.tar") or ".cpio." in x):
                    unpack(p, out, depth + 1, log) if kind_of(p) else run([SEVEN, "x", "-mmt=1", "-y", "-bso0", "-bsp0", "-o" + out, p])
                    if os.path.exists(p):
                        os.unlink(p)
        return True
    if k != "pe":
        return False
    # a program that may be an installer: something behind its sections or large resources
    size = os.path.getsize(f)
    with open(f, "rb") as fh:
        d = fh.read(1 << 16)
    try:
        im = Image(d)
    except NotPE:
        return False
    end = max([ra + rs for _, _, ra, rs, _, _ in im.sec] or [0])
    ct, cs = im.dirs[4]                                          # (the signature at the end does not count)
    over = (ct if cs and end <= ct <= size else size) - end
    if over < 20000 and im.dirs[2][1] < 200000 and b".wixburn" not in d[:4096]:
        return False
    d = Map(f)
    if over > 20000 and (b"Inno Setup" in d[:4 << 20] or d.find(b"Inno Setup Setup Data") >= 0):
        r = run(["innoextract", "-s", "-m", "-d", out, f])
        if r.returncode == 0:
            return True
        said("innoextract: %s: %s" % (os.path.basename(f), r.stdout.decode("latin1").strip()[-160:]))
        return "inno"
    if over > 4096 or b".wixburn" in d[:4096]:
        t = run([SEVEN, "l", "-slt", f]).stdout.decode("latin1")
        ty = re.findall(r"^Type = (\S+)", t, re.M)
        if any(x in ("Nsis", "7z", "zip", "Cab", "Rar", "Rar5") for x in ty):
            a = []
            if ty[0] == "PE":                                    # the archive behind the program part
                a = ["-t#"] if ty[-1] not in ("Nsis", "7z", "zip", "Cab", "Rar", "Rar5") else []
            r = run([SEVEN, "x", "-mmt=1", "-y", "-bso0", "-bsp0", "-o" + out, "-p-"] + a + [f])
            if any(fs for _, _, fs in os.walk(out)):
                return True
    # archives stored whole inside the program (bundles, self-extractors, resources)
    got = 0
    lo = min([ra for va, vs, ra, rs, _, _ in im.sec if im.dirs[2][0] and va <= im.dirs[2][0] < va + vs] + [end])
    if (over if lo == end else size - lo) < 20000:
        return False
    for sig, ext in ((b"MSCF\0\0\0\0", ".cab"), (b"7z\xbc\xaf\x27\x1c", ".7z"), (b"PK\3\4", ".zip"), (b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1", ".msi")):
        i = d.find(sig, max(lo, 0x400))
        n = 0
        while i >= 0 and n < 40:
            ln = len(d) - i
            if ext == ".cab":
                ln = struct.unpack_from("<I", d, i + 8)[0]
                if not (1000 < ln <= len(d) - i) or d[i + 24:i + 26] != b"\3\1":
                    i = d.find(sig, i + 4)
                    continue
            if ln > 20000:
                p = os.path.join(out, "part%d%s" % (got, ext))
                with open(p, "wb") as fh:
                    for q in range(i, i + ln, 1 << 20):
                        fh.write(d[q:min(q + (1 << 20), i + ln)])
                got += 1
                n += 1
                if ext != ".cab":
                    break
                i = d.find(sig, i + ln)
            else:
                i = d.find(sig, i + 4)
    return got > 0


def walk_images(path, tmp, depth=0, log=None, seen=None, limit=6000):
    """(name, file) for every executable image in a file, folder or archive"""
    seen = set() if seen is None else seen
    if os.path.isdir(path):
        for d, ds, fs in os.walk(path):
            ds.sort()
            for f in sorted(fs):
                p = os.path.join(d, f)
                if os.path.islink(p) or not os.path.isfile(p):
                    continue
                yield from walk_images(p, tmp, depth, log, seen, limit)
        return
    try:
        k = kind_of(path)
    except OSError:
        return
    if not k:
        return
    if k == "pe":
        h = hashlib.sha256()
        with open(path, "rb") as fh:
            for b in iter(lambda: fh.read(1 << 20), b""):
                h.update(b)
        if h.digest() in seen:
            return
        seen.add(h.digest())
        yield path, None
    if depth >= 5 or (k != "pe" and not (ARC.search(path) or depth == 0 or k in ("cab", "7z", "msi"))):
        return
    if k == "zip" and depth and os.path.getsize(path) < 200:
        return
    if k == "pe" and os.path.getsize(path) < 200000 and depth:
        return
    out = tempfile.mkdtemp(dir=tmp)
    try:
        r = unpack(path, out, depth, log)
        if r == "inno":
            yield path, "inno"
        elif r:
            if depth and k != "pe":
                try:
                    os.unlink(path)                              # (a part of our own unpacking: the space is needed)
                except OSError:
                    pass
            yield from walk_images(out, tmp, depth + 1, log, seen, limit)
    finally:
        shutil.rmtree(out, ignore_errors=True)


def clean(name):
    return re.sub(r"[^\x21-\x7e]|\|", "_", name)[-60:]


def scan_image(path, api, log):
    """one line of the data file: what this image needs"""
    if os.path.getsize(path) < 0x200:
        raise NotPE
    d = Map(path)
    fl = ""
    im = Image(d)
    if any(s[5] in (b"UPX0", b"UPX1") for s in im.sec) or b"UPX!" in d[:0x1000]:
        t = path + ".upx"
        if tool("upx") and run(["upx", "-q", "-d", "-o", t, path]).returncode == 0:
            d = Map(t)
            im = Image(d)
            fl = "U"
        if os.path.exists(t):
            os.unlink(t)
    imp, dly = im.imports(), im.delays()
    fl += "D" if im.chars & 0x2000 else ""
    fl += {1: "N", 2: "G", 3: "C"}.get(im.subsys, "")
    fl += "T" if im.dirs[9][0] else ""
    use = {k: set() for k in "sdlp"}
    other = set()
    names = set()
    for kd, lst in (("s", imp), ("d", dly)):
        for dll, fns in lst:
            if "." not in dll:
                dll += ".dll"
            for f in fns:
                f = api.name(dll, f)
                names.add(f)
                use[kd].add((dll, f))
    pin = []
    if im.dirs[14][0]:
        fl += "M"
        try:
            pin = im.pinvoke()
        except (struct.error, ValueError, IndexError):
            log("  .NET metadata not read: " + os.path.basename(path))
        for dll, f, a in pin:
            if not dll or not f:
                continue
            w = api.where.get(f, ())
            if f[0] == "#":
                f = api.name(dll, f)
            elif not a & 1 and not w:                            # (the runtime adds the A or W)
                for x in ("W", "A") if a & 6 != 2 else ("A", "W"):
                    if f + x in api.where:
                        f += x
                        break
            use["p"].add((dll, f))
    if names & {"GetProcAddress", "LdrGetProcedureAddress", "GetProcAddressForCaller"} or d.find(b"GetProcAddress\0") >= 0:
        fl += "g"
        for dll, f in looked_up(im, api, names, im.exports()):
            use["l"].add((dll, f))
    return im, fl, use, classes(im, api)


def scan_paths(paths, prog, api, tmp, log, only=None):
    """prog.images from every image found; a DLL of the program's own is not a need"""
    found, exe = [], []
    for root in paths:
        for f, why in walk_images(root, tmp, 0, log):
            if why == "inno":
                log("  needs Inno Setup's own unpacking: " + os.path.basename(f))
                continue
            if only and not re.search(only, f, re.I):
                continue
            try:
                im, fl, use, cls = scan_image(f, api, log)
            except NotPE:
                continue
            except (struct.error, ValueError, IndexError, MemoryError) as e:
                log("  %s: %s %s" % (os.path.basename(f), type(e).__name__, e))
                continue
            m = MACH.get(im.machine, "%04x" % im.machine)
            if m in ("arm64", "arm", "ia64"):
                continue
            if "M" in fl and m == "x86" and im.dirs[14][0]:
                o = im.off(im.dirs[14][0])
                if not struct.unpack_from("<I", im.d, o + 16)[0] & 2:
                    m = "any"                                    # IL only: runs on either
            found.append([clean(os.path.basename(f)), m, "%d.%d" % im.subver, fl, use, cls, set(), set()])
    local = {(i[1], i[0].lower()) for i in found}
    for i in found:
        a = i[1]
        for k in "sdlp":
            keep = set()
            for dll, f in i[4][k]:
                if (a, dll) in local or a == "any" and any((x, dll) in local for x in ("x86", "x64", "any")):
                    if k == "s":
                        i[7].add(clean(dll))
                    continue                                     # its own
                if api.is_sys(dll):
                    keep.add((dll, f))
                elif k in "sd":
                    i[6].add(clean(dll))
            i[4][k] = keep
        i[5] = {clean(c) for c in i[5]}
        prog.images.append(tuple(i))
    ar = collections.Counter(i[1] for i in prog.images)
    prog.arch = "x86" if ar["x86"] else "x64" if ar["x64"] else "any"
    if ar["x86"] and ar["x64"]:
        prog.arch = "x86+x64"
    return prog


# ---------------------------------------------------------------------------
# downloads
# ---------------------------------------------------------------------------
def read_list(path=LIST):
    """id | name | version | kind | URL [| option=value ...]"""
    res = collections.OrderedDict()
    for l in open(path, encoding="utf-8"):
        l = l.strip()
        if not l or l[0] in "#;":
            continue
        p = [x.strip() for x in re.split(r"\s\|\s", l)]        # (a "|" inside a pattern has no blanks around it)
        if len(p) < 5:
            sys.exit("corpus.lst: " + l)
        o = dict(x.split("=", 1) for x in p[5:] if "=" in x)
        if p[0] in res:
            sys.exit("corpus.lst: two entries " + p[0])
        res[p[0]] = (p[1], p[2], p[3], p[4], o)
    return res


def remote_zip(url, pattern, out, log):
    """only the files of a remote .zip that match, by HTTP ranges"""
    import zlib

    def get(a, b):
        r = subprocess.run(["curl", "-fsSL", "-m", "600", "-r", "%d-%d" % (a, b), url], stdout=subprocess.PIPE)
        if r.returncode:
            raise OSError("curl %d" % r.returncode)
        return r.stdout
    h = subprocess.run(["curl", "-fsSLI", "-m", "60", url], stdout=subprocess.PIPE).stdout.decode("latin1")
    size = int(re.findall(r"(?im)^content-length: *(\d+)", h)[-1])
    t = get(max(0, size - 70000), size - 1)
    e = t.rfind(b"PK\5\6")
    n, cl, co = struct.unpack_from("<HII", t, e + 10)
    if co == 0xFFFFFFFF or n == 0xFFFF:
        z = t.rfind(b"PK\6\6")
        n, cl, co = struct.unpack_from("<QQQ", t, z + 32)
    cd = get(co, co + cl - 1)
    p, k = 0, 0
    while p + 46 <= len(cd) and cd[p:p + 4] == b"PK\1\2":
        me = struct.unpack_from("<H", cd, p + 10)[0]
        cs, us, ln, le, lc = struct.unpack_from("<IIHHH", cd, p + 20)
        lo = struct.unpack_from("<I", cd, p + 42)[0]
        nm = cd[p + 46:p + 46 + ln].decode("utf-8", "replace")
        ex = cd[p + 46 + ln:p + 46 + ln + le]
        i = 0
        while i + 4 <= len(ex):
            a, b = struct.unpack_from("<HH", ex, i)
            if a == 1:
                v = [struct.unpack_from("<Q", ex, i + 4 + 8 * j)[0] for j in range(b // 8)]
                if us == 0xFFFFFFFF:
                    us = v.pop(0)
                if cs == 0xFFFFFFFF:
                    cs = v.pop(0)
                if lo == 0xFFFFFFFF:
                    lo = v.pop(0)
            i += 4 + b
        p += 46 + ln + le + lc
        if nm.endswith("/") or not re.search(pattern, nm, re.I):
            continue
        b = get(lo, lo + 30 + ln + le + 400 + cs)
        a, x = struct.unpack_from("<HH", b, 26)
        raw = b[30 + a + x:30 + a + x + cs]
        if me == 8:
            raw = zlib.decompress(raw, -15)
        elif me:
            log("  method %d: %s" % (me, nm))
            continue
        k += 1
        with open(os.path.join(out, "%03d_" % k + os.path.basename(nm)), "wb") as fh:
            fh.write(raw)
    log("  %d of %d files taken from the archive of %d MB" % (k, n, size >> 20))
    return size


SLOW = {"community.chocolatey.org": 20}


def free_mb():
    try:
        with open("/proc/meminfo") as fh:
            return int(re.search(r"MemAvailable:\s*(\d+)", fh.read()).group(1)) >> 10
    except (OSError, AttributeError):
        return 1 << 20


def fetch(ids, corpus, api, tmp, log, force=False, keep=None):
    lst, last = read_list(), ""
    for x in os.listdir(tmp):                                    # what a run that was stopped left behind
        if x.startswith("f_"):
            shutil.rmtree(os.path.join(tmp, x), ignore_errors=True)
    for i in ids or list(lst):
        if i not in lst:
            log("not in corpus.lst: " + i)
            continue
        if i in corpus.progs and not force and not ids:
            continue
        name, ver, kind, url, o = lst[i]
        while free_mb() < 900:                                  # the machine is shared: others' work first
            time.sleep(20)
        host = url.split("/")[2]
        if host in SLOW and host == last:                        # these ask for slow visitors: one package, then a pause
            time.sleep(SLOW[host])
        last = host
        w = tempfile.mkdtemp(dir=tmp, prefix="f_")
        tempfile.tempdir = w
        try:
            pr = Prog(id=i, name=name, version=ver, kind=kind, url=url, date=datetime.date.today().isoformat())
            f = os.path.join(w, "in", clean(os.path.basename(url.split("?")[0])) or "file")
            os.makedirs(os.path.dirname(f))
            if o.get("only-files"):
                pr.size = remote_zip(url, o["only-files"], os.path.dirname(f), log)
                pr.sha = "-"
                src = os.path.dirname(f)
            else:
                c = ["curl", "-fsSL", "-m", "1500", "--retry", "2", "-o", f]
                r = subprocess.run(c + [url])
                if r.returncode or not os.path.exists(f):
                    log("%s: download failed (curl %d) %s" % (i, r.returncode, url))
                    continue
                pr.size = os.path.getsize(f)
                h = hashlib.sha256()
                with open(f, "rb") as fh:
                    for b in iter(lambda: fh.read(1 << 20), b""):
                        h.update(b)
                pr.sha = h.hexdigest()
                src = f
                old = corpus.progs.get(i)
                if old and old.sha not in ("", "-", pr.sha):
                    log("%s: the file at %s is another one now" % (i, url))
                if keep and o.get("keep"):                       # somebody wants to run it
                    d = os.path.join(keep, o["keep"])
                    os.makedirs(d, exist_ok=True)
                    src = os.path.join(d, o.get("name") or os.path.basename(f))
                    shutil.move(f, src)
            scan_paths([src], pr, api, w, log, o.get("only"))
            if o.get("arch"):
                pr.images = [x for x in pr.images if x[1] in (o["arch"], "any")]
                pr.arch = o["arch"]
            if not pr.images:
                log("%s: no executable image found" % i)
                continue
            corpus.progs[i] = pr
            corpus.save()
            log("%-14s %-34s %-12s %-8s %4d images, %5d MB" % (i, name[:34], ver[:12], pr.arch, len(pr.images), pr.size >> 20))
        except (OSError, MemoryError, ValueError, struct.error) as e:
            log("%s: %s %s" % (i, type(e).__name__, e))
        finally:
            shutil.rmtree(w, ignore_errors=True)


# ---------------------------------------------------------------------------
# what a system with REX has
# ---------------------------------------------------------------------------
def pe_exports(path):
    with open(path, "rb") as fh:
        return Image(fh.read()).exports()


class Model:
    """the answer for one system: "sys" has it, "rex" RetroExtender has it,
    "stub" only as "not available", "none" nobody, "nodll" not even the DLL"""
    _rex = None

    def __init__(self, osn, api):
        self.o, self.api, self.sys = osn, api, api.old[osn]
        if Model._rex is None:
            Model._rex = self.load_rex()
        self.__dict__.update(Model._rex)
        self.nine = osn in ("w95", "w98")

    @staticmethod
    def load_rex():
        r = {"real": set(), "stub": set(), "uni": set(), "dx": set(), "rt": {}, "need": {}, "vc": {}}
        for l in open(os.path.join(ROOT, "src", "shim", "exports.txt")):
            p = l.split()
            if len(p) >= 2 and p[0][0] != "#":
                r["stub" if p[1].startswith(("rexb_", "rexg_")) else "real"].add(p[0])
        r["ords"] = {(d.lower(), int(o)): n for d, o, n in re.findall(r'\{ *"([^"]+)", *(\d+), *"([^"]+)" *\}', open(os.path.join(ROOT, "include", "rexordmap.h")).read())}
        for k, v in json.load(open(os.path.join(HERE, "ords.json"))).items():        # (tools/mkords.py)
            d, o = k.split("#")
            r["ords"].setdefault((d.lower(), int(o)), v)
        for l in open(os.path.join(ROOT, "src", "uni", "exports.txt")):
            p = l.split()
            if len(p) >= 2 and p[0][0] != "#":
                r["uni"].add(p[0])
        f = os.path.join(ROOT, "src", "dx", "exports.txt")
        for l in open(f) if os.path.exists(f) else ():
            p = l.split()
            if p and p[0][0] != "#":
                r["dx"].add(p[0])
        h = open(os.path.join(ROOT, "include", "rexdlls.h")).read()
        r["gone"] = {m.lower() for m in re.findall(r'\{ *"([^"]+)", *"REXSHIM\.DLL" *\}', h)}
        r["alt"] = {a.lower(): b.lower() for a, b in re.findall(r'\{ *"([^"]+)", *"(WSOCK32\.DLL|REXDW\.DLL|REXDX\.DLL)" *\}', h)}
        sys.path.insert(0, HERE)
        import mkpkg
        d = os.path.join(ROOT, "runtime", "rosrt")
        for dl, need in mkpkg.ROSRT_SET:
            p = os.path.join(d, dl)
            if os.path.exists(p):
                r["rt"][dl] = pe_exports(p)
                r["need"][dl] = need
        for d in ("vcrt", "ucrt"):
            d = os.path.join(ROOT, "runtime", d)
            for f in os.listdir(d) if os.path.isdir(d) else ():
                if f.lower().endswith(".dll"):
                    r["vc"][f.lower()] = pe_exports(os.path.join(d, f))
        ini = os.path.join(ROOT, "runtime", "vcrt", "VCRT.INI")    # 8.3 file names -> the DLLs' own
        for l in open(ini) if os.path.exists(ini) else ():
            a, _, b = l.strip().partition("=")
            if b.lower() in r["vc"]:
                r["vc"][a.lower()] = r["vc"][b.lower()]
        import mkvcrt
        r["keep"] = mkvcrt.KEEP                                    # (what the runtime folder of a release has besides)
        for n, k in (("REXDW", "dwrite.dll"),):
            p = os.path.join(ROOT, "runtime", "dwrite", "x86", n + ".DLL")
            r["dw"] = pe_exports(p) if os.path.exists(p) else set()
        return r

    def shim(self, fn):
        return "rex" if fn in self.real else "stub" if fn in self.stub else None

    def status(self, dll, fn):
        c = self.api.canon(dll, fn)
        have = self.sys.get(dll) if dll in self.sys else self.sys.get(c)
        if fn[0] == "#" and not (have and fn in have):             # by number: the name RetroExtender knows for it
            fn = self.ords.get((c, int(fn[1:]))) or self.ords.get((dll, int(fn[1:])), fn)
        if c == "ws2_32.dll" and have is None:
            have = self.sys.get("wsock32.dll")
        if self.nine and have and fn in have and fn[-1] == "W" and c in ("kernel32.dll", "user32.dll", "gdi32.dll", "advapi32.dll", "shell32.dll"):
            return "rex" if fn in self.uni or fn in self.real else "sys" if fn in NINE_W else "w-stub"
        if have and fn in have:
            return "sys"
        if self.nine and fn in self.uni:
            return "rex"
        if CRT.match(dll) or CRT.match(c):
            v = self.vc.get(dll) or self.vc.get(c)
            if v:
                return "rex" if fn in v else "none"
            if self.keep.match(dll):
                return "rex"
        rt = self.rt.get(c)
        need = [x for x in self.need[c].split(",") if x] if rt is not None else ()
        if rt is not None and (have is None or any(x not in have for x in need)):
            if fn in rt:
                return "rex"
        s = self.shim(fn)
        if s == "rex":
            return s
        if self.alt.get(c) == "rexdx.dll" and fn in self.dx or c == "dwrite.dll" and fn in self.dw:
            return "rex"
        if s:
            return s
        if have is None and c not in self.gone and dll not in self.gone and c not in self.alt and rt is None and not dll.startswith("api-ms-win-core-") and c != "kernelbase.dll":
            return "nodll"                                         # (LoadLibrary gives KERNEL32 for KERNELBASE, rexcore.c)
        return "none"


GUESS = {"exit", "time", "block", "OutOfMemory", "PostError", "CorExitProcess"}
NOISE = {"Extract", "Escape", "Rectangle", "Polygon", "Ellipse", "Open", "Close", "Collect", "Load", "Save", "Free", "Alloc", "GetSize", "Sleep", "Beep"}
# the wide functions Windows 95 / 98 do implement
NINE_W = set("""lstrlenW lstrcpyW lstrcatW GetCommandLineW MessageBoxW MessageBoxExW TextOutW ExtTextOutW GetTextExtentPointW GetTextExtentPoint32W
GetCharWidthW EnumResourceLanguagesW EnumResourceNamesW EnumResourceTypesW FindResourceW FindResourceExW lstrcpynW lstrcmpW lstrcmpiW
WideCharToMultiByte MultiByteToWideChar GetStringTypeW GetStringTypeExW CommandLineToArgvW FoldStringW""".split())


def needs(prog, arch):
    """(dll, fn) -> the strongest way the program needs it: s, d, p, l"""
    res = {}
    for im in prog.images:
        if im[1] != arch and im[1] != "any":
            continue
        for k in "lpds":
            for x in im[4][k]:
                res[x] = k if k == "s" or res.get(x) != "s" and (k == "d" or res.get(x) != "d") else res[x]
    return res


def at_start(prog, arch):
    """the images that are there when the program (each of its .exe files) starts;
    all of them for a package of DLLs"""
    by, todo = {}, []
    for im in prog.images:
        if im[1] in (arch, "any"):
            by.setdefault(im[0].lower(), []).append(im)
            if "D" not in im[3]:
                todo.append(im)
    if not todo:
        return [im for v in by.values() for im in v]
    seen, res = set(), []
    while todo:
        im = todo.pop()
        if id(im) in seen:
            continue
        seen.add(id(im))
        res.append(im)
        for d in im[7]:
            todo += by.get(d.lower(), [])
    return res


def rank(corpus, api, osn, arch="x86", kinds="sdlp"):
    m, tab, starts, n = Model(osn, api), {}, 0, 0
    for p in corpus.progs.values():
        nd = needs(p, arch)
        if not any(im[1] == arch for im in p.images):
            if not (arch == "x86" and p.arch == "any"):
                continue
        n += 1
        bad = 0
        first = set()
        for im in at_start(p, arch):
            first |= im[4]["s"]
        for (dll, fn), k in nd.items():
            st = m.status(dll, fn)
            if st == "sys" or k == "l" and api.canon(dll, fn) in ("opengl32.dll", "vulkan-1.dll"):
                continue                                         # (OpenGL's extensions are asked of the driver)
            if k == "l" and (fn in NOISE or not re.search(r"[A-Z0-9_]", fn)):
                continue                                         # words, and the C run time's names for its own error messages
            if k == "s" and (dll, fn) in first:
                k = "S"
                bad = bad or st in ("none", "nodll", "w-stub")
            if k.lower() in kinds:
                c = api.canon(dll, fn)
                e = tab.setdefault((c, fn), {"st": st, "by": {}})
                old = e["by"].get(p.id)
                if old is None or "Ssdpl".index(k) < "Ssdpl".index(old):
                    e["by"][p.id] = k
                if st in ("none", "nodll") and e["st"] not in ("none", "nodll"):
                    e["st"] = st
        starts += not bad
    return tab, starts, n


def weight(e):
    c = collections.Counter(e["by"].values())
    return (c["S"] * 1.0 + c["s"] * 0.8 + c["d"] * 0.7 + c["p"] * 0.5 + c["l"] * 0.4, len(e["by"]))


def main():
    ap = argparse.ArgumentParser(add_help=True, usage=__doc__)
    ap.add_argument("cmd")
    ap.add_argument("args", nargs="*")
    for a, d in (("id", ""), ("name", ""), ("version", ""), ("kind", ""), ("url", ""), ("sha256", ""), ("sys", "nt31"), ("arch", "x86"), ("state", "none,nodll,stub"),
                 ("ways", "sdlp"), ("keep", ""), ("dll", ""), ("only", ""), ("tmp", os.environ.get("TMPDIR", "/tmp")), ("data", DATA)):
        ap.add_argument("--" + a, default=d)
    ap.add_argument("--top", type=int, default=100)
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args()
    if a.cmd in ("fetch", "scan"):                               # (a machine others use too)
        import resource
        resource.setrlimit(resource.RLIMIT_DATA, (450 << 20, 450 << 20))
    log = lambda s: (print(s), sys.stdout.flush())
    if a.cmd == "winapi":
        return build_winapi(a.args[0])
    api = Api()
    co = Corpus(a.data)
    if a.cmd == "scan":
        i = a.id or re.sub(r"\W+", "", a.name.lower())[:16] or clean(os.path.basename(a.args[0]))
        p = Prog(id=i, name=a.name or i, version=a.version, kind=a.kind, url=a.url, sha=a.sha256, date=datetime.date.today().isoformat())
        if len(a.args) == 1 and os.path.isfile(a.args[0]):
            p.size = os.path.getsize(a.args[0])
            if not p.sha:
                p.sha = hashlib.sha256(open(a.args[0], "rb").read()).hexdigest()
        scan_paths(a.args, p, api, a.tmp, log, a.only)
        if not p.images:
            sys.exit("no executable image found")
        co.progs[i] = p
        co.save()
        log("%s: %d images" % (i, len(p.images)))
    elif a.cmd == "fetch":
        fetch(a.args, co, api, a.tmp, log, a.force, a.keep)
    elif a.cmd == "rank":
        tab, starts, n = rank(co, api, a.sys, a.arch, a.ways)
        want = set(a.state.split(","))
        rows = [(weight(e), k, e) for k, e in tab.items() if e["st"] in want and (not a.dll or k[0].startswith(a.dll))]
        rows.sort(key=lambda r: (-r[0][0], -r[0][1], r[1]))
        log("; %s, %s: %d programs, %d of them have every function they are bound to; %d functions listed" % (SYSNAME[a.sys], a.arch, n, starts, len(rows)))
        log("; programs that need it to start / to load one of their DLLs / delay-load / P-Invoke / look up; state; function")
        for w, (dll, fn), e in rows[:a.top]:
            c = collections.Counter(e["by"].values())
            log("%3d %3d %3d %3d %3d  %-6s %-16s %-44s %s" % (c["S"], c["s"], c["d"], c["p"], c["l"], e["st"], dll[:-4] if dll.endswith(".dll") else dll, fn, ",".join(sorted(e["by"], key=lambda x: "Ssdpl".index(e["by"][x]))[:4])))
    elif a.cmd == "dlls":                                        # whole DLLs a system has not and REX has no stand-in for
        m, t = Model(a.sys, api), {}
        for p in co.progs.values():
            for (dll, fn), k in needs(p, a.arch).items():
                c = api.canon(dll, fn)
                if m.status(dll, fn) == "nodll" and k in a.ways:
                    e = t.setdefault(dll if not dll.startswith(("api-", "ext-")) else c, {})
                    e.setdefault("by", {}).setdefault(p.id, k)
                    e.setdefault("fn", set()).add(fn)
        for d, e in sorted(t.items(), key=lambda x: (-len(x[1]["by"]), x[0]))[:a.top]:
            c = collections.Counter(e["by"].values())
            log("%-28s %3d programs (%s)  %s" % (d, len(e["by"]), " ".join("%s%d" % x for x in sorted(c.items())), " ".join(sorted(e["fn"]))[:150]))
    elif a.cmd == "summary":
        log("system   programs  complete   functions: REX has  only 'not available'  nobody   (bound at load:  n.a. / nobody)")
        for o in SYSTEMS:
            tab, starts, n = rank(co, api, o, a.arch)
            c = collections.Counter(e["st"] for e in tab.values())
            s = collections.Counter(e["st"] for e in tab.values() if {"s", "S"} & set(e["by"].values()))
            log("%-8s %8d %9d %20d %20d %7d   %23d / %d" % (SYSNAME[o], n, starts, c["rex"], c["stub"], c["none"] + c["nodll"] + c["w-stub"], s["stub"], s["none"] + s["nodll"] + s["w-stub"]))
    elif a.cmd == "show":
        for x in a.args:
            if x in co.progs:
                p = co.progs[x]
                log("%s: %s %s (%s) %s" % (p.id, p.name, p.version, p.arch, p.url))
                ms = {o: Model(o, api) for o in ([a.sys] if a.sys else SYSTEMS)}
                nd = needs(p, a.arch if a.arch in p.arch or p.arch == "any" else p.arch)
                for o, m in ms.items():
                    by = {}
                    for (dll, fn), k in nd.items():
                        st = m.status(dll, fn)
                        if st in ("none", "nodll", "stub", "w-stub"):
                            by.setdefault((st, k), []).append(api.canon(dll, fn)[:-4] + "!" + fn)
                    for (st, k), v in sorted(by.items()):
                        log("  %-7s %-5s %s: %s" % (SYSNAME[o], st, k, " ".join(sorted(v))))
            else:
                for p in co.progs.values():
                    r = [(im[0], k, dl) for im in p.images for k in "sdlp" for dl, f in im[4][k] if f == x or dl == x]
                    if r:
                        log("%-14s %s" % (p.id, " ".join(sorted({"%s:%s" % (k, n) for n, k, _ in r}))[:200]))
    elif a.cmd == "gaps":                                        # these programs side by side: what is missing, on which systems
        ps = [co.progs[x] for x in a.args if x in co.progs]
        ms, tab = [Model(o, api) for o in SYSTEMS], {}
        for p in ps:
            for (dll, fn), k in needs(p, a.arch).items():
                if k not in a.ways:
                    continue
                if k == "l" and (dll == "opengl32.dll" or fn in GUESS):              # (extensions a driver is asked for; words that are names, too)
                    continue
                st = "".join({"none": "n", "nodll": "n", "w-stub": "n", "stub": "u"}.get(m.status(dll, fn), ".") for m in ms)
                if st.strip("."):
                    e = tab.setdefault((api.canon(dll, fn)[:-4], fn), {"st": st, "by": {}})
                    e["by"][p.id] = k
        log("; n = nobody has it, u = only the answer 'not available', . = there; systems: " + " ".join(SYSNAME[o] for o in SYSTEMS))
        for (dll, fn), e in sorted(tab.items(), key=lambda t: (min("sdpl".index(k) for k in t[1]["by"].values()), "n" not in t[1]["st"], t[0])):
            log("%s  %s  %-22s %-42s %s" % (min(e["by"].values(), key="sdpl".index), e["st"], dll, fn, ",".join(sorted(e["by"]))))
    elif a.cmd == "classes":
        c = collections.defaultdict(set)
        for p in co.progs.values():
            for im in p.images:
                for x in im[5]:
                    c[x].add(p.id)
        for x, s in sorted(c.items(), key=lambda t: (-len(t[1]), t[0]))[:a.top]:
            log("%4d  %-60s %s" % (len(s), x, ",".join(sorted(s)[:5])))
    elif a.cmd == "table":
        log("| Program | Version | Machine | Images | Kind | Source | SHA-256 (first 16) | Scanned |")
        log("|---|---|---|---|---|---|---|---|")
        for p in sorted(co.progs.values(), key=lambda p: (p.kind, p.name.lower(), p.version)):
            log("| %s | %s | %s | %d | %s | %s | %s | %s |" % (p.name, p.version, p.arch, len(p.images), p.kind, p.url, p.sha[:16], p.date))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
