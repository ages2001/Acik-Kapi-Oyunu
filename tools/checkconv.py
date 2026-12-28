#!/usr/bin/env python3
"""checkconv.py - check that every REXSHIM export pops exactly the arguments
the real Windows function's callers push.

A stdcall function cleans its own arguments off the stack (`_name@N`); a
cdecl one leaves that to the caller.  An export that disagrees with the
system's function moves the caller's stack pointer and its locals with it,
which shows up much later as "impossible" data.  The expected form of each
name comes from the MinGW-w64 import libraries (`__imp__Name@N` or
`__imp__Name`), the implemented form from the compiled objects: the MinGW
x86 objects (`_rex_X@N`) and the Open Watcom ones (wdis labels).
by the Retro Driver Consortium (initial development: ages2001)

usage: python3 tools/checkconv.py      (after build/build.sh)
exit status 1 when a mismatch is found
"""
import glob, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIBS = "/usr/i686-w64-mingw32/lib"


# functions with a variable argument list that the import library names @0:
# cdecl in the SDK headers (WINAPIV), on every Windows
VARARGS = {"ShellMessageBoxA", "ShellMessageBoxW", "TraceMessage"}
# stdcall by the SDK headers (WINOLEAPI), but without "@N" in mingw-w64's import library
UNMARKED = {"CoIncrementMTAUsage", "CoDecrementMTAUsage"}
# mingw-w64's import library contradicts its own header and the SDK's (four arguments)
SIZES = {"GetPackagePath": {16}}

# written in assembly language ("naked"): the C declaration says cdecl, the code itself ends with "ret 16" (shimapi334.c)
NAKED = {"_alldvrm", "_aulldvrm"}

# where the import library is wrong: rtutils.h declares four arguments, and
# MDIINK.DLL of Office 2007 pushes four and leaves them to the function
CORRECT = {"TraceVprintfExA": 16, "TraceVprintfExW": 16}


def expected():
    std, cd = {}, set()
    for lib in glob.glob(os.path.join(LIBS, "lib*.a")):
        out = subprocess.run(["i686-w64-mingw32-nm", "-g", lib], capture_output=True, text=True).stdout
        for m in re.finditer(r" [TI] __imp__(\w+?)(?:@(\d+))?$", out, re.M):
            if m.group(2) is None:
                cd.add(m.group(1))
            else:
                std.setdefault(m.group(1), set()).add(int(m.group(2)))
    std.update(SIZES)
    return std, cd


def implemented():
    mg, wc = {}, {}
    for o in glob.glob(os.path.join(ROOT, "build", "obj", "x86-shim*.o")):
        out = subprocess.run(["i686-w64-mingw32-nm", "-g", "--defined-only", o], capture_output=True, text=True).stdout
        for m in re.finditer(r" T _(\w+?)(?:@(\d+))?$", out, re.M):
            mg[m.group(1)] = int(m.group(2)) if m.group(2) else -1
    env = dict(os.environ)
    env["PATH"] += ":/opt/watcom/binl64:/opt/watcom/binl"
    for o in glob.glob(os.path.join(ROOT, "build", "obj", "nt31-shim*.obj")):
        out = subprocess.run(["wdis", o], capture_output=True, text=True, env=env).stdout
        for m in re.finditer(r"\s_(\w+)@(\d+):$", out, re.M):
            wc[m.group(1)] = int(m.group(2))
        for m in re.finditer(r"\s_(\w+):$", out, re.M):
            wc.setdefault(m.group(1), -1)
    return mg, wc


def main():
    std, cd = expected()
    mg, wc = implemented()
    bad = 0
    for line in open(os.path.join(ROOT, "src", "shim", "exports.txt")):
        t = line.split()
        if len(t) < 2 or line.startswith("#"):
            continue
        name, sym = t[0], t[1]
        for tag, have in (("mingw", mg), ("watcom", wc)):
            if sym not in have:
                continue
            n = have[sym]
            if (name in VARARGS and n < 0) or (name in NAKED and n < 0) or CORRECT.get(name) == n:
                continue
            if name in std and n not in std[name]:
                print("%s: %s is %s, the system's takes %s bytes" % (tag, name, "cdecl" if n < 0 else "stdcall@%d" % n, "/".join(map(str, sorted(std[name])))))
                bad += 1
            elif name in cd and name not in std and name not in UNMARKED and n > 0:
                print("%s: %s is stdcall@%d, the system's is cdecl" % (tag, name, n))
                bad += 1
    print("checkconv: %d mismatch(es)" % bad)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
