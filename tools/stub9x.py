#!/usr/bin/env python3
"""stub9x.py - imports that end on a Windows 9x stub after REX's patch

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/stub9x.py SYSDIR PAYLOAD_DIR [PAYLOAD_DIR ...]

SYSDIR holds the system DLLs of a Windows 95 / 98 / ME installation.  Many of
their exports are stubs - "xor eax,eax / mov cl,n / jmp <common routine>",
which sets ERROR_CALL_NOT_IMPLEMENTED and returns 0, 1, -1, 50 or 120 by the
high nibble of n.  The script finds them by that code pattern and lists, for
every PE file under the payload folders, the imports that would still reach a
stub on such a system: a *W name REXUNI does not carry, or another name
REXSHIM has no hand-written function for.  (REXSETUP and REXLDR apply the
same test on the target, src/common/rexhost.h.)
"""
import os
import re
import sys
import collections

import pefile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)


def names(path, array):
    t = open(os.path.join(ROOT, path)).read().split(array)[1].split("};")[0]
    return set(re.findall(r'"([A-Za-z0-9_]+)"', t))


def stubs(sysdir):
    out = {}
    seen = set()
    for fn in sorted(os.listdir(sysdir)):
        low = fn.lower()
        if not low.endswith(".dll") or low in seen:
            continue
        seen.add(low)
        try:
            pe = pefile.PE(os.path.join(sysdir, fn), fast_load=True)
            pe.parse_data_directories(directories=[0])
            syms = pe.DIRECTORY_ENTRY_EXPORT.symbols
        except Exception:
            continue
        ret = {}
        for s in syms:
            if not s.name or not s.address:
                continue
            try:
                d = pe.get_data(s.address, 16)
            except Exception:
                continue
            if len(d) == 16 and d[:4] == b"\x6A\x78\xFF\x15" and (d[8:11] == b"\x33\xC0\xC2" or (d[8] == 0xB8 and d[13] == 0xC2)):
                ret[s.name.decode()] = "120, 0 or an error number"        # SHELL32, WINMM, CryptoAPI
            if len(d) == 16 and d[0] == 0x33 and d[1] == 0xC0 and d[2] == 0xB1 and d[4] == 0xE9:
                ret[s.name.decode()] = {0: "0", 1: "1", 0xD: "50", 0xE: "120", 0xF: "-1"}.get(d[3] >> 4, "0")
        if ret:
            out[low] = ret
    return out


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    st = stubs(argv[0])
    uni = names("include/rexuniapis.h", "REX_UNI_APIS[]")
    shim = names("include/rexapis.h", "REX_SHIM_APIS[]")
    core = names("include/rexcorel.h", "REX_CORE_APIS[]")
    print("stub exports: " + ", ".join("%s %d" % (k, len(v)) for k, v in sorted(st.items())))
    hits = collections.defaultdict(set)
    for root in argv[1:]:
        for dp, _, files in os.walk(root):
            for f in files:
                if not f.lower().endswith((".exe", ".dll")):
                    continue
                try:
                    pe = pefile.PE(os.path.join(dp, f), fast_load=True)
                    pe.parse_data_directories(directories=[1, 13])
                except Exception:
                    continue
                descs = list(getattr(pe, "DIRECTORY_ENTRY_IMPORT", [])) + list(getattr(pe, "DIRECTORY_ENTRY_DELAY_IMPORT", []))
                for d in descs:
                    dll = d.dll.decode().lower()
                    if dll.startswith("api-ms-win-core-"):
                        dll = "kernel32.dll"
                    for i in d.imports:
                        if not i.name or getattr(i, "import_by_ordinal", False):
                            continue
                        n = i.name.decode()
                        if n not in st.get(dll, {}):
                            continue
                        if n in core or n in uni:
                            continue
                        if n in shim:
                            continue
                        hits[(dll, n, st[dll][n])].add(f)
    for (dll, n, r), fs in sorted(hits.items()):
        print("%-14s %-36s returns %-3s %s" % (dll, n, r, ", ".join(sorted(fs)[:4]) + (" ..." if len(fs) > 4 else "")))
    print("%d imports reach a stub" % len(hits))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
