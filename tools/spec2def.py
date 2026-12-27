#!/usr/bin/env python3
"""spec2def.py FILE.spec DLLNAME NM OUT.def OBJ... - the exports of a Wine module as a linker's .def file

by the Retro Driver Consortium (initial development: ages2001)

A Wine .spec file lists a DLL's exports: "@ stdcall Name(args) [implementation]", with an ordinal or "@", flags
(-private, -noname, -arch=..., -ordinal) and stubs.  Written are the ones OBJ define, under their plain names (the
objects spell a stdcall function _Name@bytes); forwards ("dll.function") are kept as forwards.  Functions the
module takes from another one and gives on (-import) become forwards to the DLL named in SPEC_IMPORT; forwards to a
DLL named in SPEC_LOCAL are this one's own (its objects are among OBJ).
"""
import os
import re
import subprocess
import sys

SIZE = {"int64": 8, "double": 8, "int128": 16}


def main():
    if len(sys.argv) < 6:
        sys.exit(__doc__)
    spec, dll, nm, out, objs = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:]
    x64 = "x86_64" in nm
    syms = {}
    for ln in subprocess.run([nm] + objs, capture_output=True, text=True, check=True).stdout.splitlines():
        w = ln.split()
        if len(w) == 3 and w[1] in "TDBRC":
            s = w[2]
            if not x64 and s.startswith("_"):
                s = s[1:]
            syms[re.sub(r"@\d+$", "", s)] = (w[2], w[1])
    lines, missing = [], []
    for ln in open(spec, encoding="latin1"):
        ln = ln.split("#")[0].strip()
        g = re.match(r"(@|\d+)\s+(stdcall|cdecl|varargs|extern|stub|fastcall|thiscall|equate)\s+((?:-\S+\s+)*)(\S+?)\s*(?:\(([^)]*)\))?(?:\s+(\S+))?$", ln)
        if not g:
            continue
        ordn, kind, flags, name, args, impl = g.groups()
        a = re.search(r"-arch=(\S+)", flags or "")
        if a and not ({"win32", "i386"} if not x64 else {"win64", "x86_64"}) & set(a[1].split(",")):
            continue
        if kind in ("stub", "equate"):
            continue
        impl = impl or name
        extra = (" @%s" % ordn if ordn != "@" else "") + (" NONAME" if "-noname" in flags and ordn != "@" else "") + (" DATA" if kind == "extern" else "")
        if "-private" in flags:
            extra += " PRIVATE"
        if "." in impl and impl.split(".")[0] in os.environ.get("SPEC_LOCAL", "").split():      # a DLL that is part of this one
            impl = impl.split(".", 1)[1]
        if "." in impl:
            lines.append("  %s=%s%s" % (name, impl, extra)); continue
        if impl not in syms and "-import" in flags and os.environ.get("SPEC_IMPORT"):
            lines.append("  %s=%s.%s%s" % (name, os.environ["SPEC_IMPORT"], impl, extra)); continue
        if impl not in syms:
            missing.append(name); continue
        real = syms[impl][0]
        if not x64 and real.startswith("_"):
            real = real[1:]
        lines.append("  %s%s%s" % (name, "" if real == name else "=%s" % real, extra))
    with open(out, "w") as f:
        f.write("LIBRARY %s\nEXPORTS\n%s\n" % (dll, "\n".join(lines)))
    print("%s: %d exports%s" % (dll, len(lines), ", not defined: " + " ".join(missing) if missing else ""))


if __name__ == "__main__":
    main()
