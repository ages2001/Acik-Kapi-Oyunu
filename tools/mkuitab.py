#!/usr/bin/env python3
"""mkuitab.py - glyph metrics for REXSHIM's DrawFrameControl, measured on a real host

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkuitab.py UIREAL.BMP > src/shim/shimui20.h

UIREAL.BMP is what build/obj/test/UITEST.EXE saves on a host that has
DrawFrameControl (it was run on NT 4.0 Workstation, 96 dpi): the same list of
controls REXSHIM draws.  This script reads the glyphs of the size sweep
(squares of 9..30 pixels for caption and scroll buttons and check boxes,
7..26 for the menu glyphs), describes each one as a simple figure - a cross
of two strokes, a bar, a box with a thick top, two such boxes, a triangle, a
check mark - and prints the numbers of those figures (position, extent,
thickness) per size as C tables.  A figure that does not reproduce the
measured glyph exactly is listed on stderr and gets a zero row: REXSHIM then
draws that size from proportions.
"""
import sys
from PIL import Image

CELL, COLS, FIRST = 36, 24, 746


def main():
    im = Image.open(sys.argv[1]).convert("RGB")

    def cell(i, n):
        x = (i % COLS) * CELL + 4
        y = (i // COLS) * CELL + 4
        return [[im.getpixel((x + c, y + r)) == (0, 0, 0) for c in range(n)] for r in range(n)]

    G = {}
    i = FIRST
    for s in range(9, 31):
        for kind in range(5):
            G[("cap", kind, s)] = cell(i, s); i += 1
    for s in range(9, 31):
        for kind in range(4):
            G[("scr", kind, s)] = cell(i, s); i += 1
    for s in range(9, 31):
        G[("chk", 0, s)] = cell(i, s); i += 1
        i += 1                                  # the radio button: drawn from its own pattern
    for s in range(7, 27):
        for kind in (0, 1, 2, 4):
            G[("men", kind, s)] = cell(i, s); i += 1

    def inner(m, inset):
        n = len(m)
        return [[m[y][x] and inset <= x < n - inset and inset <= y < n - inset for x in range(n)] for y in range(n)]

    def bbox(m):
        ys = [y for y, r in enumerate(m) if any(r)]
        xs = [x for r in m for x, v in enumerate(r) if v]
        return (min(xs), min(ys), max(xs) - min(xs) + 1, max(ys) - min(ys) + 1) if xs else None

    def blank(n):
        return [[False] * n for _ in range(n)]

    def rect(m, l, t, r, b):
        for y in range(max(t, 0), min(b, len(m))):
            for x in range(max(l, 0), min(r, len(m))):
                m[y][x] = True

    # ---- the figures (the same code as in shimapi20.c, in Python) ----
    def f_close(n, x, y, w, h, th, off):
        m = blank(n)
        for i in range(h):
            a, b = max(i + off, 0), min(i + off + th, w)
            rect(m, x + a, y + i, x + b, y + i + 1)
            rect(m, x + w - b, y + i, x + w - a, y + i + 1)
        return m

    def f_box(m, x, y, w, h, tt, ts=1):
        rect(m, x, y, x + w, y + tt)
        rect(m, x, y, x + ts, y + h)
        rect(m, x + w - ts, y, x + w, y + h)
        rect(m, x, y + h - ts, x + w, y + h)

    def f_max(n, x, y, w, h, tt, ts):
        m = blank(n); f_box(m, x, y, w, h, tt, ts); return m

    def f_restore(n, bx, by, bw, bh, fx, fy, fw, fh, tt, ts):
        m = blank(n); f_box(m, bx, by, bw, bh, tt, ts)
        for yy in range(fy, fy + fh):
            for xx in range(fx, fx + fw):
                m[yy][xx] = False
        f_box(m, fx, fy, fw, fh, tt, ts)
        return m

    def f_tri(n, d, ax, ay, k):
        m = blank(n)
        for i in range(k):
            if d == 0: rect(m, ax - i, ay + i, ax + i + 1, ay + i + 1)
            elif d == 1: rect(m, ax - i, ay - i, ax + i + 1, ay - i + 1)
            elif d == 2: rect(m, ax + i, ay - i, ax + i + 1, ay + i + 1)
            else: rect(m, ax - i, ay - i, ax - i + 1, ay + i + 1)
        return m

    def f_check(n, x, y, v, nl, th):
        m = blank(n)
        for j in range(v + 1 + nl):
            top = nl - (v - j) if j <= v else nl - (j - v)
            rect(m, x + j, y + top, x + j + 1, y + top + th)
        return m

    def f_dot(n, x, y, w):
        m = blank(n); rect(m, x, y, x + w, y + w)
        if w >= 4:
            for (cx, cy) in ((x, y), (x + w - 1, y), (x, y + w - 1), (x + w - 1, y + w - 1)):
                m[cy][cx] = False
        return m

    miss = []

    def fit(key, m, cands):
        for name, args, make in cands:
            if make() == m:
                return args
        miss.append(key)
        return None

    out = []

    def table(name, fields, rows, lo):
        out.append("/* %s: %s; row 0 is size %d */" % (name, ", ".join(fields), lo))
        out.append("static const signed char %s[][%d] = {" % (name, len(fields)))
        for r in rows:
            out.append("    { " + ", ".join("%d" % v for v in (r or [0] * len(fields))) + " },")
        out.append("};")

    rows = {k: [] for k in ("close", "min", "max", "restore", "up", "down", "left", "right", "check")}
    for s in range(9, 31):
        m = inner(G[("cap", 0, s)], 2); b = bbox(m)
        rows["close"].append(fit(("close", s), m, [(0, [b[0], b[1], b[2], b[3], th, off],
                             (lambda th=th, off=off: f_close(s, b[0], b[1], b[2], b[3], th, off)))
                             for th in range(1, 7) for off in range(-3, 2)]))
        m = inner(G[("cap", 1, s)], 2); b = bbox(m)
        rows["min"].append(fit(("min", s), m, [(0, list(b), lambda: [[b[0] <= x < b[0] + b[2] and b[1] <= y < b[1] + b[3]
                                                                      for x in range(s)] for y in range(s)])]))
        m = inner(G[("cap", 2, s)], 2); b = bbox(m)
        rows["max"].append(fit(("max", s), m, [(0, [b[0], b[1], b[2], b[3], tt, ts], (lambda tt=tt, ts=ts: f_max(s, b[0], b[1], b[2], b[3], tt, ts)))
                                                for ts in (1, 2) for tt in range(1, 6)]))
        m = inner(G[("cap", 3, s)], 2); b = bbox(m)
        c = []
        for bw in range(3, b[2] + 1):
            for bh in range(3, b[3] + 1):
                for fw in range(3, b[2] + 1):
                    for fh in range(3, b[3] + 1):
                        for tt, ts in ((1, 1), (2, 1), (3, 1), (3, 2), (4, 2)):
                            a = [b[0] + b[2] - bw, b[1], bw, bh, b[0], b[1] + b[3] - fh, fw, fh, tt, ts]
                            c.append((0, a, (lambda a=a: f_restore(s, *a))))
        rows["restore"].append(fit(("restore", s), m, c))
        for d, nm in enumerate(("up", "down", "left", "right")):
            m = inner(G[("scr", d, s)], 2); b = bbox(m)
            k = b[3] if d < 2 else b[2]
            ax = b[0] + (b[2] - 1) // 2 if d < 2 else (b[0] if d == 2 else b[0] + b[2] - 1)
            ay = (b[1] if d == 0 else b[1] + b[3] - 1) if d < 2 else b[1] + (b[3] - 1) // 2
            rows[nm].append(fit((nm, s), m, [(0, [ax, ay, k], lambda: f_tri(s, d, ax, ay, k))]))
        m = inner(G[("chk", 0, s)], 2); b = bbox(m)
        rows["check"].append(fit(("check", s), m, [(0, [b[0], b[1], v, nl, th], (lambda v=v, nl=nl, th=th: f_check(s, b[0], b[1], v, nl, th)))
                                                    for v in range(0, 6) for nl in range(1, 12) for th in range(1, 6)]))
    mrows = {k: [] for k in ("marrow", "mcheck", "mdot")}
    for s in range(7, 27):
        m = G[("men", 0, s)]; b = bbox(m)
        ax, ay, k = b[0] + b[2] - 1, b[1] + (b[3] - 1) // 2, b[2]
        mrows["marrow"].append(fit(("marrow", s), m, [(0, [ax, ay, k], lambda: f_tri(s, 3, ax, ay, k))]))
        m = G[("men", 1, s)]; b = bbox(m)
        mrows["mcheck"].append(fit(("mcheck", s), m, [(0, [b[0], b[1], v, nl, th], (lambda v=v, nl=nl, th=th: f_check(s, b[0], b[1], v, nl, th)))
                                                       for v in range(0, 6) for nl in range(1, 12) for th in range(1, 6)]))
        m = G[("men", 2, s)]; b = bbox(m)
        mrows["mdot"].append(fit(("mdot", s), m, [(0, [b[0], b[1], b[2]], lambda: f_dot(s, b[0], b[1], b[2]))]))
        if G[("men", 4, s)] != G[("men", 0, s)]:
            miss.append(("marrowright differs from marrow", s))

    out.append("/* shimui20.h - generated by tools/mkuitab.py from a UITEST run on NT 4.0; do not edit.")
    out.append(" * Where Windows 95 / NT 4.0 put each DrawFrameControl glyph, per size of the")
    out.append(" * control's square (positions are relative to the square's top left corner).")
    out.append(" * A row of zeros: no simple figure matched, draw from proportions. */")
    out.append("#define UI20_LO 9\n#define UI20_HI 30\n#define UI20_MLO 7\n#define UI20_MHI 26")
    table("ui20_close", ["x", "y", "w", "h", "stroke", "offset"], rows["close"], 9)
    table("ui20_min", ["x", "y", "w", "h"], rows["min"], 9)
    table("ui20_max", ["x", "y", "w", "h", "top", "side"], rows["max"], 9)
    table("ui20_restore", ["bx", "by", "bw", "bh", "fx", "fy", "fw", "fh", "top", "side"], rows["restore"], 9)
    for nm in ("up", "down", "left", "right"):
        table("ui20_" + nm, ["apex x", "apex y", "rows"], rows[nm], 9)
    table("ui20_check", ["x", "y", "vertex column", "long leg", "thickness"], rows["check"], 9)
    table("ui20_marrow", ["apex x", "apex y", "columns"], mrows["marrow"], 7)
    table("ui20_mcheck", ["x", "y", "vertex column", "long leg", "thickness"], mrows["mcheck"], 7)
    table("ui20_mdot", ["x", "y", "side"], mrows["mdot"], 7)
    print("\n".join(out))
    for k in miss:
        sys.stderr.write("no exact figure: %s\n" % (k,))


if __name__ == "__main__":
    main()
