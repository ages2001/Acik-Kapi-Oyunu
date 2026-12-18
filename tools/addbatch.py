#!/usr/bin/env python3
"""addbatch.py - wire a new REXSHIM source file (src/shim/shimapi<N>.c) into the build

by ages2001

    python3 tools/addbatch.py NUM "comment" [Name[=symbol] ...]

Adds, for batch NUM:
  * build/build.sh: shimapi<NUM> in the three REXSHIM object lists (mingw
    x86, mingw x64, Open Watcom) and everywhere those lists are passed on;
  * src/shim/exports.txt: "Name  rex_Name" lines (or the given symbol) under
    a "# shimapi<NUM>.c: comment" heading, before the generated bulk stubs;
  * include/rexapis.h: the names, so the patcher knows REXSHIM has them.
With no names only build.sh is changed.  Afterwards run
    python3 tools/mkstubs.py && python3 tools/mkbulk.py && python3 tools/mkstubs.py
    build/build.sh && build/build.sh test
    python3 tools/verify_build.py && python3 tools/checkconv.py
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    num, comment, names = sys.argv[1], sys.argv[2], sys.argv[3:]
    mod = "shimapi" + num
    p = os.path.join(ROOT, "build", "build.sh")
    s = open(p).read()
    if not re.search(r"\b%s(?![0-9])" % mod, s):   # not yet in the build (any position)
        for tier, var, ext in (("x86", "o", "o"), ("x64", "o", "o"), ("nt31", "w", "obj")):
            m = re.search(r'local %s1="\$OBJ/%s-shimapi\.%s"[^\n]*' % (var, tier, ext), s)
            last = max(int(x) for x in re.findall(r' %s(\d+)="' % var, " " + m.group(0)))
            line = m.group(0) + ' %s%d="$OBJ/%s-%s.%s"' % (var, last + 1, tier, mod, ext)
            s = s[:m.start()] + line + s[m.end():]
            # the lines of this tier's block that pass the list on
            end = s.index("\n    fi\n", m.start())
            blk = s[m.start():end]
            blk = blk.replace(' shimgen2 shimgen; do', ' %s shimgen2 shimgen; do' % mod, 1)
            blk = blk.replace('"$%s%d"' % (var, last), '"$%s%d" "$%s%d"' % (var, last, var, last + 1))
            blk = blk.replace('$%s%d}' % (var, last), '$%s%d $%s%d}' % (var, last, var, last + 1))
            s = s[:m.start()] + blk + s[end:]
        open(p, "w").write(s)
        print("build.sh: added", mod)
    if not names:
        return
    pairs = []
    for n in names:
        name, _, sym = n.partition("=")
        pairs.append((name, sym or "rex_" + name))
    p = os.path.join(ROOT, "src", "shim", "exports.txt")
    s = open(p).read()
    mark = "# generated bulk stubs (tools/mkbulk.py)"
    have = set(l.split()[0] for l in s[:s.index(mark)].splitlines() if l.strip() and not l.startswith("#"))
    add = ["# %s.c: %s" % (mod, comment)] + ["%-40s %s" % (a, b) for a, b in pairs if a not in have]
    s = s.replace(mark, "\n".join(add) + "\n" + mark, 1)
    open(p, "w").write(s)
    p = os.path.join(ROOT, "include", "rexapis.h")
    s = open(p).read()
    mark = "    /* batch 42: directory changes */"
    add = "    /* batch %s: %s */\n    %s\n" % (num, comment, " ".join('"%s",' % a for a, _ in pairs))
    s = s.replace(mark, add + mark, 1)
    open(p, "w").write(s)
    print("exports.txt, rexapis.h: %d name(s)" % len(pairs))


if __name__ == "__main__":
    main()
