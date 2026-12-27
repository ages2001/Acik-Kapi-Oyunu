#!/usr/bin/env python3
"""implib.py DEF OUT.a DLLTOOL - import library of a DLL built by tools/mkwine.sh
by the Retro Driver Consortium (initial development: ages2001)

Its .def file says  name=symbol@bytes ; a program calls symbol@bytes and the
DLL exports name: dlltool wants that as  symbol@bytes  with --kill-at, and
names that differ from their symbol as  symbol@bytes == name .
"""
import os
import re
import subprocess
import sys

lib, out, tool = sys.argv[1:4]
o = []
for l in open(lib):
    m = re.match(r"\s+(\S+?)(?:=(\S+))?(\s+@\d+)?(\s+NONAME|\s+DATA|\s+PRIVATE)*\s*$", l)
    if not m or l.startswith("LIBRARY"):
        o.append(l.strip()); continue
    if "PRIVATE" in l:
        continue
    name, sym = m.group(1), m.group(2) or m.group(1)
    n = re.search(r"@\d+$", sym)
    call = name + (n.group(0) if n else "")
    o.append("  %s%s" % (call, " DATA" if "DATA" in l else ""))
t = out + ".def"
open(t, "w").write("\n".join(o) + "\n")
subprocess.check_call([tool, "-k", "-d", t, "-l", out])
os.unlink(t)
