#!/usr/bin/env python3
"""mknetdef.py - the exports of REXNET.DLL, from the .spec files of the Wine modules in it

by the Retro Driver Consortium (initial development: ages2001)

    mknetdef.py list SPEC_DIR                     name, DLL, argument bytes of every function
    mknetdef.py def  SPEC_DIR NM OUT.DEF OUT.KEEP OBJ...   (tools/mknet.sh, at link time)
        OUT.DEF   the exports that OBJ define, under their plain names
        OUT.KEEP  the same as the objects spell them: what stays visible when
                  each module's other global names are made local (two modules
                  may use one name for different things)

SPEC_DIR holds dlls/<module>/<module>.spec as in the Wine sources.
"""
import os
import re
import subprocess
import sys

MODULES = ["wininet", "winhttp", "urlmon", "crypt32", "cryptnet", "cryptui", "wintrust", "secur32", "bcrypt", "rsaenh", "advapi32"]
SIZE = {"int64": 8, "double": 8, "int128": 16}
PRIVATE = {"DllMain", "DllGetClassObject", "DllCanUnloadNow", "DllRegisterServer", "DllUnregisterServer", "DllInstall", "DllGetVersion"}


def functions(spec_dir):
    """name -> (module, argument bytes, arguments, name in the source) of a module's __stdcall functions"""
    out = {}
    for m in MODULES:
        for ln in open(os.path.join(spec_dir, m, m + ".spec"), encoding="latin1"):
            g = re.match(r"\s*(?:@|\d+)\s+stdcall\s+((?:-\S+\s+)*)([A-Za-z_]\w*)\(([^)]*)\)\s*(\S*)", ln)
            if not g:
                continue
            flags, name, args, impl = g.groups()
            if name in PRIVATE or "." in impl:
                continue
            if m == "advapi32" and not name.startswith("Crypt"):
                continue                     # ADVAPI32: its CryptoAPI only
            if "-arch=" in flags and "i386" not in flags and "win32" not in flags:
                continue
            out.setdefault(name, (m, sum(SIZE.get(a, 4) for a in args.split()), len(args.split()), impl or name))
    return out


def main():
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == "list":
        for n, (m, b, c, i) in sorted(functions(a[1]).items()):
            print("%-50s %-9s %d" % (n, m, b))
        return
    if len(a) < 6 or a[0] != "def":
        sys.exit(__doc__)
    fn = functions(a[1])
    syms = {}
    for ln in subprocess.run([a[2]] + a[5:], capture_output=True, text=True, check=True).stdout.splitlines():
        w = ln.split()
        if len(w) == 3 and w[1] == "T":
            syms[re.sub(r"@\d+$", "", w[2][1:] if w[2].startswith("_") else w[2])] = w[2]
    own = [n for n in fn if fn[n][3] in syms]
    line = lambda n: n if fn[n][3] == n else "%s=%s" % (n, syms[fn[n][3]].replace("_", "", 1) if "@" in syms[fn[n][3]] else syms[fn[n][3]])
    with open(a[3], "w") as f:
        f.write("LIBRARY REXNET.DLL\nEXPORTS\n" + "".join("  %s\n" % line(n) for n in sorted(own)) + "  RexNetGetClassObject\n")
    with open(a[4], "w") as f:
        f.write("".join(sorted(set(syms[fn[n][3]] + "\n" for n in own))))
    miss = sorted(n for n in fn if fn[n][3] not in syms)
    print("%d exports; %d of the .spec files not built: %s" % (len(own) + 1, len(miss), " ".join(miss)[:400]))


if __name__ == "__main__":
    main()
