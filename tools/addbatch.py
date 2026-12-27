#!/usr/bin/env python3
"""addbatch.py - export the functions of a REXSHIM source file (src/shim/shimapi<N>.c)

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/addbatch.py NUM "comment" [Name[=symbol] ...]

Adds, for batch NUM:
  * src/shim/exports.txt: "Name  rex_Name" lines (or the given symbol) under
    a "# shimapi<NUM>.c: comment" heading, before the generated bulk stubs;
  * include/rexapis.h: the names, so the patcher knows REXSHIM has them.
build/build.sh compiles every .c file of src/shim by itself.  Afterwards run
    python3 tools/mkstubs.py && python3 tools/mkbulk.py && python3 tools/mkstubs.py
    build/build.sh shim && build/build.sh core && build/build.sh loader
    python3 tools/verify_build.py && python3 tools/checkconv.py
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    num, comment, names = sys.argv[1], sys.argv[2], sys.argv[3:]
    mod = "shimapi" + num
    if not os.path.exists(os.path.join(ROOT, "src", "shim", mod + ".c")):
        print("note: src/shim/%s.c does not exist yet (build.sh compiles every file of src/shim)" % mod)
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
