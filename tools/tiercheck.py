#!/usr/bin/env python3
"""tiercheck.py - will this PE load on each legacy Windows?

by the Retro Driver Consortium (initial development: ages2001)

Checks every import of a PE file against the real export tables of the system
DLLs of each target OS (tools/osexp/<os>.gz: every PE32 DLL in the system
folder of the test disk images) and reports, per OS, missing DLLs and missing functions.  Also checks
the PE subsystem version against what the OS loader accepts.

    python3 tools/tiercheck.py FILE.EXE [FILE.DLL ...]
    python3 tools/tiercheck.py --dump-db exports.json   (build tools/osexp)

DLLs shipped next to the file (or listed with --local DIR) count as present, so
an app's own DLLs and REX's DLLs are resolved by their own export tables.
"""
import gzip
import json
import os
import sys

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
DB = os.path.join(HERE, "osexp")
# subsystem version (major, minor) each loader accepts at most
MAXSUB = {"nt31": (3, 10), "nt35": (3, 50), "nt351": (3, 51), "w95": (4, 0), "w98": (4, 10), "nt4": (4, 0), "w2k": (5, 0)}
NAMES = {"nt31": "NT 3.1", "nt35": "NT 3.5", "nt351": "NT 3.51", "w95": "Windows 95 RTM", "w98": "Windows 98 FE",
         "nt4": "NT 4.0 SP1", "w2k": "Windows 2000"}
# modules that only ever load inside Explorer (no Explorer on NT 3.x)
EXPLORER_ONLY = {"rexprop.dll"}
# modules that only ever load on Windows 9x (REXUNI: the *W layer is
# redirected there only; NT has working wide APIs)
WIN9X_ONLY = {"rexuni.dll"}


def load_db():
    """tools/osexp/<os>.gz: one line per DLL, "<dll> <export> <export> ..." """
    db = {}
    for f in sorted(os.listdir(DB)):
        if not f.endswith(".gz"):
            continue
        o = f[:-3]
        db[o] = {}
        with gzip.open(os.path.join(DB, f), "rt") as fh:
            for line in fh:
                parts = line.split()
                if parts:
                    ex = set()
                    for t in parts[1:]:      # "#ord" or "#ord=name" or "name"
                        if t.startswith("#"):
                            ex.add(t.split("=", 1)[0])
                        else:
                            ex.add(t)
                    db[o][parts[0].lower()] = ex
    return db


FORWARDS = {}     # local dll path -> {export: "TARGETDLL.Function"}


def exports_of(path):
    """Export names, "#ordinal" entries and forwarders, read straight from
    the export directory (pefile drops entries of very large tables, e.g.
    the non-virtual thunks among Qt5Widgets' 8327 exports)."""
    import struct
    pe = pefile.PE(path, fast_load=True)
    s = set()
    fw = {}
    d = pe.OPTIONAL_HEADER.DATA_DIRECTORY[0]
    img = pe.get_memory_mapped_image() if d.VirtualAddress and d.Size else b""
    if d.VirtualAddress + 40 > len(img):      # packed image: the table is built at run time
        d = None
    if d is not None and d.VirtualAddress and d.Size:
        (_c, _t, _mj, _mn, _nm, base, nf, nn, af, an, ao) = struct.unpack_from("<IIHHIIIIIII", img, d.VirtualAddress)
        lo, hi = d.VirtualAddress, d.VirtualAddress + d.Size
        funcs = struct.unpack_from("<%dI" % nf, img, af) if nf and af + 4 * nf <= len(img) else ()
        for k, rva in enumerate(funcs):
            if rva:
                s.add("#%d" % (base + k))
        for k in range(nn):
            if an + 4 * k + 4 > len(img) or ao + 2 * k + 2 > len(img):
                break
            r = struct.unpack_from("<I", img, an + 4 * k)[0]
            o = struct.unpack_from("<H", img, ao + 2 * k)[0]
            name = img[r:r + 512].split(b"\0")[0].decode("latin1")
            s.add(name)
            if o < len(funcs) and lo <= funcs[o] < hi:
                fw[name] = img[funcs[o]:funcs[o] + 256].split(b"\0")[0].decode("latin1")
    FORWARDS[os.path.basename(path).lower()] = fw
    return s

def imports_of(pe):
    """{dll: [names]} as the loader reads them: from OriginalFirstThunk (the
    import name table) when present, else from FirstThunk.  pefile reports
    the on-disk IAT, which a REX-patched image leaves stale on purpose."""
    imps = {}
    wide = pe.OPTIONAL_HEADER.Magic == 0x20B
    tsz, flag = (8, 1 << 63) if wide else (4, 1 << 31)
    data = pe.__data__
    for e in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
        rva = e.struct.OriginalFirstThunk or e.struct.FirstThunk
        names = []
        try:
            off = pe.get_offset_from_rva(rva)
            while True:
                v = int.from_bytes(data[off:off + tsz], "little")
                if v == 0:
                    break
                if v & flag:
                    names.append("#%d" % (v & 0xFFFF))
                else:
                    names.append(pe.get_string_at_rva((v & 0x7FFFFFFF) + 2).decode("latin1"))
                off += tsz
        except Exception:
            names = [(i.name.decode() if i.name else "#%d" % i.ordinal) for i in e.imports]
        imps.setdefault(e.dll.decode().lower(), []).extend(names)
    return imps


def local_dlls(dirs):
    m = {}
    for d in dirs:
        for f in os.listdir(d):
            if f.lower().endswith(".dll"):
                try:
                    m[f.lower()] = exports_of(os.path.join(d, f))
                except pefile.PEFormatError:
                    pass
    return m


def check(path, db, local):
    pe = pefile.PE(path)
    is_exe = not (pe.FILE_HEADER.Characteristics & 0x2000)   # IMAGE_FILE_DLL
    sub = (pe.OPTIONAL_HEADER.MajorSubsystemVersion,
           pe.OPTIONAL_HEADER.MinorSubsystemVersion)
    imps = imports_of(pe)
    res = {}
    if pe.FILE_HEADER.Machine == 0x8664:
        return sub, {"x64": []}           # XP x64 only; no x86 OS applies
    for o, dlls in db.items():
        prob = []
        if o in ("nt31", "nt35", "nt351") and os.path.basename(path).lower() in EXPLORER_ONLY:
            res[o] = []
            continue
        if o in ("nt31", "nt35", "nt351", "nt4", "w2k") and os.path.basename(path).lower() in WIN9X_ONLY:
            res[o] = []
            continue
        # the loader checks the subsystem version of the EXE only (XP runs
        # VC++ 2015 DLLs marked 6.00), so DLLs are not held to it
        if is_exe and sub > MAXSUB.get(o, (9, 9)):
            prob.append("subsystem %d.%02d > loader max %d.%02d" % (sub + MAXSUB[o]))
        for dll, fns in imps.items():
            have = local.get(dll, dlls.get(dll))
            if have is None:
                prob.append("missing DLL %s" % dll)
                continue
            miss = [f for f in fns if f not in have]
            if miss:
                prob.append("%s: %s" % (dll, " ".join(miss)))
            if dll in local:          # forwarders of a shipped DLL must resolve too
                bad = []
                for f in fns:
                    tgt = FORWARDS.get(dll, {}).get(f)
                    if not tgt or "." not in tgt:
                        continue
                    tdll, tfn = tgt.split(".", 1)
                    tdll = tdll.lower() + ".dll"
                    th = local.get(tdll, dlls.get(tdll))
                    if th is None or (not tfn.startswith("#") and tfn not in th):
                        bad.append("%s->%s" % (f, tgt))
                if bad:
                    prob.append("%s forwards: %s" % (dll, " ".join(bad)))
        res[o] = prob
    return sub, res


def main(argv):
    if len(argv) >= 2 and argv[0] == "--dump-db":
        src = json.load(open(argv[1]))
        os.makedirs(DB, exist_ok=True)
        for o, dlls in src.items():
            with gzip.open(os.path.join(DB, o + ".gz"), "wt") as fh:
                for dll in sorted(dlls):
                    fh.write(dll + " " + " ".join(dlls[dll]) + "\n")
        return 0
    localdirs = []
    files = []
    it = iter(argv)
    for a in it:
        if a == "--local":
            localdirs.append(next(it))
        else:
            files.append(a)
    db = load_db()
    bad = 0
    for f in files:
        local = local_dlls(localdirs + [os.path.dirname(os.path.abspath(f))])
        sub, res = check(f, db, local)
        print("%s  (subsystem %d.%02d)" % (f, sub[0], sub[1]))
        for o in sorted(res, key=lambda k: list(MAXSUB).index(k) if k in MAXSUB else 9):
            p = res[o]
            print("  %-16s %s" % (NAMES.get(o, o) if o != "x64" else "XP x64",
                                     "OK" if not p else "FAIL"))
            for x in p:
                print("      - " + x)
            bad += bool(p)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
