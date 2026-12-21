#!/usr/bin/env python3
# verify_build.py - sanity-check the produced RetroExtender binaries
# by ages2001
#
#  1. every shipped binary is present (bin/x86 = universal NT 3.1..XP + 9x,
#     bin/x64 = XP x64);
#  2. the shim DLLs export their full API sets under the exact Win32 names;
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

X86 = ["REXSHIM.dll", "REXCORE.dll", "REXUNI.dll", "REXPROP.dll",
       "REXPATCH.exe", "REXLDR.exe", "REXSETUP.exe", "REXUNINS.exe", "REXCFG.exe"]
X64 = ["REXSHIM.dll", "REXCORE.dll", "REXPROP.dll",
       "REXPATCH.exe", "REXLDR.exe", "REXSETUP.exe", "REXUNINS.exe", "REXCFG.exe"]
REQUIRED = ["bin/x86/" + f for f in X86] + ["bin/x64/" + f for f in X64]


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
NEED = {"REXSHIM.dll": SHIM_APIS, "REXUNI.dll": UNI_APIS}

bad = 0
for f in REQUIRED:
    if not os.path.isfile(f):
        print("MISSING:", f)
        bad += 1

for f in REQUIRED:
    base = os.path.basename(f)
    if base not in NEED or not os.path.isfile(f):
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
NEEDS_REX = {"VERTEST.exe", "REXSYNCT.exe", "LVTEST.exe", "TVTEST.exe", "DDTEST.exe", "CBXTEST.exe", "DRVTEST.exe", "TABTEST.exe", "IMGTEST.exe", "TBTEST.exe"}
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

if bad:
    print("\n%d problem(s)" % bad)
    sys.exit(1)
print("\nall required binaries present, complete and loadable")
