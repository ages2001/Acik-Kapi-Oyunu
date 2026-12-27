#!/usr/bin/env python3
# verify_build.py - sanity-check the produced RetroExtender binaries
# by the Retro Driver Consortium (initial development: ages2001)
#
#  1. every shipped binary is present (bin/x86 = universal NT 3.1..XP + 9x,
#     bin/x64 = XP x64);
#  2. the shim DLLs export their full API sets under the exact Win32 names;
#  (5. below: every function of REXSHIM's own is known to the patcher)
#  3. every bin/x86 binary loads on NT 3.1, Windows 95 RTM, Windows 98 FE and
#     Windows 2000 (tools/tiercheck.py against the real system export tables).
import os
import sys

try:
    import pefile
except ImportError:
    print("pefile not installed; skipping deep checks")
    sys.exit(0)

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tiercheck  # noqa: E402

X86 = ["REXSHIM.dll", "REXCORE.dll", "REXUNI.dll", "REXDX.dll", "REXWRT.dll", "REXPROP.dll",
       "REXPATCH.exe", "REXLDR.exe", "REXLDR.com", "REXSETUP.exe", "REXUNINS.exe", "REXCFG.exe"]
X64 = ["REXSHIM.dll", "REXCORE.dll", "REXPROP.dll",
       "REXPATCH.exe", "REXLDR.exe", "REXSETUP.exe", "REXUNINS.exe", "REXCFG.exe"]
REQUIRED = ["bin/x86/" + f for f in X86] + ["bin/x64/" + f for f in X64]
SYSTEM = ["bin/x86/REXK.SYS"]       # kernel mode: only that it is there (tools/mkrexk.py checks its imports)


def api_list(header, marker):
    names, on = [], False
    for line in open(header):
        if marker in line:
            on = True
            continue
        if on:
            if "};" in line:
                break
            names += [t.strip().strip('",') for t in line.split(",")
                      if t.strip().startswith('"')]
    return names


SHIM_APIS = api_list("include/rexapis.h", "REX_SHIM_APIS[]") + api_list("include/rexbulk.h", "REX_BULK_APIS[]")
UNI_APIS = api_list("include/rexuniapis.h", "REX_UNI_APIS[]")
CORE_APIS = api_list("include/rexcorel.h", "REX_CORE_APIS[]")        # without the export no program starts that imports one of them (c0000139)
NEED = {"REXSHIM.dll": SHIM_APIS, "REXUNI.dll": UNI_APIS, "REXCORE.dll": CORE_APIS}

bad = 0
for f in REQUIRED + SYSTEM:
    if not os.path.isfile(f):
        print("MISSING:", f)
        bad += 1

for f in REQUIRED:
    base = os.path.basename(f)
    if base not in NEED or not os.path.isfile(f) or (base == "REXCORE.dll" and "x86" not in f):      # (x64: REXCORE puts itself in at run time)
        continue
    have = tiercheck.exports_of(f)
    miss = [n for n in NEED[base] if n not in have]
    if miss:
        print("MISSING EXPORTS in %s: %s" % (f, " ".join(miss)))
        bad += 1
    else:
        print("OK: %s exports all %d APIs" % (f, len(NEED[base])))

db = tiercheck.load_db()
for f in REQUIRED:
    if not os.path.isfile(f):
        continue
    sub, res = tiercheck.check(f, db, tiercheck.local_dlls([os.path.dirname(f)]))
    fails = {o: p for o, p in res.items() if p}
    if fails:
        bad += 1
        for o, p in fails.items():
            print("LOAD FAIL %s on %s: %s" % (f, tiercheck.NAMES.get(o, o), "; ".join(p)))
print("loadability: %d x86 binaries checked on %s"
      % (len(X86), ", ".join(tiercheck.NAMES[o] for o in tiercheck.MAXSUB)))

# 4. the guest probes (build/obj/test, built by "build.sh test").  Most run
#    unpatched on the oldest systems and must import nothing those lack; the
#    ones named here are meant to be installed through REX (they probe what
#    REX provides) or are built for the newer tiers only.
import glob
NEEDS_REX = {"MIXTEST.exe", "VERTEST.exe", "GRTEST.exe", "WMTEST.exe", "VFWTEST.exe", "REXSYNCT.exe", "LVTEST.exe", "TVTEST.exe", "DDTEST.exe", "CBXTEST.exe", "DRVTEST.exe", "TABTEST.exe", "IMGTEST.exe", "TBTEST.exe", "GPTEST.exe",
             "WS2TEST.exe", "V6TEST.exe", "NCTEST.exe", "AFDTEST.exe", "DHTEST.exe", "POLLT.exe", "GLTEST.exe", "GLCMP.exe",
             "PALTEST.exe", "GDXTEST.exe",      # DIB sections: REX's, or those of NT 3.5 and later
             "UNITEST.exe"}      # the UNICODE layer: menu item functions of Windows 98 and later
probes = sorted(glob.glob("build/obj/test/*.exe"))
for f in probes:
    if os.path.basename(f) in NEEDS_REX:
        continue
    sub, res = tiercheck.check(f, db, tiercheck.local_dlls([os.path.dirname(f)]))
    fails = {o: p for o, p in res.items() if p}
    if fails:
        bad += 1
        for o, p in fails.items():
            print("LOAD FAIL %s on %s: %s" % (f, tiercheck.NAMES.get(o, o), "; ".join(p)))
if probes:
    print("loadability: %d guest probes checked" % len(probes))

# 5. what REX itself imports on NT 3.1 (its export lists, tools/osexp): a
#    function REXSHIM provides to programs is not therefore one it may import
#    (measured: a CompareStringA import kept REXSHIM from loading on NT 3.1)
import gzip
try:
    import pefile
except ImportError:
    pefile = None
if pefile and os.path.isfile("tools/osexp/nt31.gz"):
    nt31 = {}
    for ln in gzip.open("tools/osexp/nt31.gz", "rt"):
        w = ln.split()
        if w:
            nt31[w[0].upper()] = set(w[1:])
    for f in ("bin/x86/REXSHIM.dll", "bin/x86/REXCORE.dll", "bin/x86/REXLDR.exe", "bin/x86/REXLDR.com", "bin/x86/REXDX.dll", "bin/x86/REXWRT.dll"):
        if not os.path.isfile(f):
            continue
        pe = pefile.PE(f, fast_load=True)
        pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_IMPORT"]])
        for d in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
            have = nt31.get(d.dll.decode().upper())
            if have is None:
                continue
            miss = [i.name.decode() for i in d.imports if i.name and i.name.decode() not in have]
            if miss:
                bad += 1
                print("NT 3.1 LACKS %s imports of %s: %s" % (d.dll.decode(), f, " ".join(miss)))
    print("NT 3.1 imports of REXSHIM, REXCORE, REXLDR, REXDX, REXWRT checked")

# 5. a function of REXSHIM's own (exports.txt: rex_*) that the patcher's list
#    (include/rexapis.h) does not have is never put in place where the system
#    has the DLL (measured: Chrome 159 went on calling NT 3.1's CreateNamedPipeW).
#    Meant so: REX's own names, and DLLs replaced as a whole ("whole-DLL redirect").
skip, away = False, []
for ln in open("src/shim/exports.txt"):
    if ln.startswith("#"):
        skip = "whole-DLL redirect" in ln
        continue
    w = ln.split()
    if len(w) > 1 and w[1].startswith("rex_") and not skip and not w[0].startswith(("Rex", "?")) and w[0] not in SHIM_APIS:
        away.append(w[0])
if away:
    bad += 1
    print("NOT IN include/rexapis.h (tools/addbatch.py adds both):", " ".join(away[:40]))

if bad:
    print("\n%d problem(s)" % bad)
    sys.exit(1)
print("\nall required binaries present, complete and loadable")
