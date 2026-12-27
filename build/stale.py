#!/usr/bin/env python3
"""stale.py - which sources have to be compiled again?

by the Retro Driver Consortium (initial development: ages2001)

    python3 -I build/stale.py OBJDIR TIER EXT "FLAGS" source.c ...

Prints the sources whose object (OBJDIR/TIER-<name>.EXT) is missing, older
than the source or than any header it includes ("..." includes, followed
through include/, src/common/ and the including file's own folder), or was
built with other flags.  FLAGS is remembered per object group in
OBJDIR/.flags-TIER-EXT.  "build.sh clean" starts from nothing.
"""
import os
import re
import sys

INC = ["include", os.path.join("src", "common"), os.path.join("build", "obj")]
RX = re.compile(rb'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)
_deps = {}


def newest(path, seen):
    """mtime of path and of everything it includes"""
    path = os.path.normpath(path)
    if path in seen:
        return 0
    seen.add(path)
    try:
        m = os.stat(path).st_mtime_ns
    except OSError:
        return 0
    if path not in _deps:
        with open(path, "rb") as fh:
            names = [n.decode("latin1") for n in RX.findall(fh.read())]
        found = []
        for n in names:
            for d in [os.path.dirname(path)] + INC:
                p = os.path.join(d, n)
                if os.path.exists(p):
                    found.append(p)
                    break
        _deps[path] = found
    for p in _deps[path]:
        m = max(m, newest(p, seen))
    return m


def main():
    obj, tier, ext, flags = sys.argv[1:5]
    mark = os.path.join(obj, ".flags-%s-%s" % (tier, ext))
    try:
        old = dict(l.rstrip("\n").split("\t", 1) for l in open(mark))
    except (OSError, ValueError):
        old = {}
    out = []
    for s in sys.argv[5:]:
        base = os.path.splitext(os.path.basename(s))[0]
        o = os.path.join(obj, "%s-%s.%s" % (tier, base, ext))
        try:
            t = os.stat(o).st_mtime_ns
        except OSError:
            t = -1
        if t < 0 or old.get(base) != flags or t <= newest(s, set()):
            out.append(s)
            old[base] = flags
    with open(mark + ".tmp%d" % os.getpid(), "w") as fh:
        for k in sorted(old):
            fh.write("%s\t%s\n" % (k, old[k]))
    os.replace(mark + ".tmp%d" % os.getpid(), mark)
    print("\n".join(out))


if __name__ == "__main__":
    main()
