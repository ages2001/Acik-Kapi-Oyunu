#!/usr/bin/env python3
"""mkpropk.py - src/shim/propkeys.h: the names of Windows' properties and their keys
by the Retro Driver Consortium (initial development: ages2001)

    tools/mkpropk.py PROPKEY.H...

The names follow from the constants of the SDK's header as Wine and mingw-w64
have it: PKEY_Audio_ChannelCount is "System.Audio.ChannelCount".  The table is
one string per format id: "Audio.ChannelCount\\7Audio.Format\\2...", the number
in front of the next name as text, to keep it small.  The type is taken from
the kind of name (IsX / HasX: a truth value, DateX: a time, XSize: 64 bits ...)
where the property is a well-known one; everything else is text.
"""
import re, sys, os
keys = {}
for f in sys.argv[1:]:
    for l in open(f, errors="replace"):
        m = re.match(r"\s*DEFINE_PROPERTYKEY\(\s*PKEY_(\w+)\s*,(.*)\)\s*;", l)
        if not m or m.group(1) in ("Null",) or m.group(1).startswith("PropList_"):
            continue
        v = [int(x.strip().rstrip("uUlL"), 0) for x in m.group(2).split(",")]
        if len(v) != 12:
            continue
        g = (v[0], v[1], v[2]) + tuple(v[3:11])
        keys.setdefault(g, {}).setdefault(v[11], m.group(1).replace("_", "."))
        # (names whose own words hold an underscore do not exist among them)
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
o = ["/* propkeys.h - the names of Windows' properties and their keys", " * by the Retro Driver Consortium (initial development: ages2001) - made by tools/mkpropk.py (names from the PKEY_ constants of Wine's and mingw-w64's propkey.h, LGPL) */",
     "static const struct { G239 f; const char *n; } PROPKEYS[] = {"]
n = 0
for g, d in sorted(keys.items()):
    s = "".join("%s=%d;" % (name, pid) for pid, name in sorted(d.items())); n += len(d)
    o.append("    { { 0x%08XUL, 0x%04X, 0x%04X, { %s } }," % (g[0], g[1], g[2], ", ".join("0x%02X" % x for x in g[3:])))
    while s:
        k = s.rfind(";", 0, 120) + 1 or len(s)
        o.append('      "%s"' % s[:k]); s = s[k:]
    o[-1] += " },"
o.append("};"); o.append("")
open(os.path.join(root, "src", "shim", "propkeys.h"), "w").write("\n".join(o))
print(n, "properties,", len(keys), "format ids")
