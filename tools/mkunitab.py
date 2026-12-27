#!/usr/bin/env python3
# mkunitab.py - the character tables of REXUNI (src/uni/unitab.h)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   python3 -I tools/mkunitab.py [OUT.H]        (default: src/uni/unitab.h)
#
# Windows 95/98 know upper case, lower case and character types for the ANSI
# code page only; Windows NT answers for all of Unicode (CharUpperW,
# LCMapStringW, GetStringTypeW, IsCharAlphaW ...).  The tables are made from
# the Unicode data that comes with Python, for the Basic Multilingual Plane:
#   case   only pairs that map both ways, as in NT's own table (so U+0130,
#          U+0131, U+017F, the final sigma, the micro sign keep their form)
#   types  CT_CTYPE1, by runs
import sys, os, unicodedata

UP, LO, DI, SP, PU, CN, BL, XD, AL, DF = 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200
CAT = {"Lu": AL | UP, "Ll": AL | LO, "Lt": AL | UP | LO, "Lm": AL, "Lo": AL, "Mn": PU, "Mc": PU, "Me": PU, "Nd": DI, "Nl": AL, "No": 0,
       "Zs": SP, "Zl": SP, "Zp": SP, "Cc": CN, "Cf": 0, "Cs": 0, "Co": 0}


def simple(c, f):
    s = f(chr(c))
    return ord(s) if len(s) == 1 and ord(s) < 0x10000 else c


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "src", "uni", "unitab.h")
    pairs = []                                       # (upper, lower)
    for c in range(0x10000):
        if 0xD800 <= c < 0xE000:
            continue
        lo = simple(c, str.lower)
        if lo != c and simple(lo, str.upper) == c:
            pairs.append((c, lo))
    # runs: first upper, how many, step, distance
    runs = []
    for u, l in pairs:
        if runs:
            r = runs[-1]
            if l - u == r[3] and r[1] < 65535 and ((r[1] == 1 and u - r[0] in (1, 2)) or (r[1] > 1 and u == r[0] + r[1] * r[2])):
                if r[1] == 1:
                    r[2] = u - r[0]
                r[1] += 1
                continue
        runs.append([u, 1, 1, l - u])
    types = []
    for c in range(0x10000):
        cat = unicodedata.category(chr(c)) if not 0xD800 <= c < 0xE000 else "Cs"
        t = 0 if cat == "Cn" else DF | (CAT[cat] if cat in CAT else PU)
        if c in (9, 0x20, 0xA0, 0x3000):
            t |= BL
        if 9 <= c <= 13 or c == 0x85:
            t |= SP
        if chr(c) in "0123456789abcdefABCDEF" or 0xFF10 <= c <= 0xFF19 or 0xFF21 <= c <= 0xFF26 or 0xFF41 <= c <= 0xFF46:
            t |= XD
        types.append(t)
    trun = []
    # upper and lower case letters alternate in many blocks: such a stretch is
    # one run whose type is that of its first character, and "alternating"
    c = 0
    while c < 0x10000:
        n = c + 1
        while n < 0x10000 and types[n] == types[c]:
            n += 1
        a = c + 1
        ul = {DF | AL | UP, DF | AL | LO}
        if types[c] in ul:
            while a < 0x10000 and types[a] in ul and types[a] != types[a - 1]:
                a += 1
        if a - c > max(n - c, 3):
            trun.append((c, types[c] | 0x8000))
            c = a
        else:
            trun.append((c, types[c]))
            c = n
    with open(out, "w", newline="\n") as f:
        f.write("/* unitab.h - made by tools/mkunitab.py from Unicode %s; do not edit.\n" % unicodedata.unidata_version)
        f.write(" * %d pairs of upper and lower case letters in %d runs, character types in %d runs */\n" % (len(pairs), len(runs), len(trun)))
        f.write("/* first upper case letter, how many, step, distance to the lower case one */\n")
        f.write("static const struct { WORD c, n; signed char step; long d; } UT_CASE[] = {\n")
        for i in range(0, len(runs), 6):
            f.write("    " + " ".join("{0x%04X,%d,%d,%d}," % tuple(r) for r in runs[i:i + 6]) + "\n")
        f.write("};\n")
        f.write("/* first character of a run, CT_CTYPE1 flags (8000h: upper and lower case take turns) */\n")
        f.write("static const struct { WORD c, t; } UT_TYPE[] = {\n")
        for i in range(0, len(trun), 10):
            f.write("    " + " ".join("{0x%04X,0x%X}," % r for r in trun[i:i + 10]) + "\n")
        f.write("};\n")
    print("unitab: %d pairs, %d runs; types %d runs, %d bytes" % (len(pairs), len(runs), len(trun), 12 * len(runs) + 4 * len(trun)))


main()
