#!/usr/bin/env python3
"""mktz.py SYSTEM.REG > src/shim/shimtz.h : the time zones of today's Windows as a C table
by the Retro Driver Consortium (initial development: ages2001)

SYSTEM.REG is the machine's part of a Wine prefix ("wineboot -i" makes one):
Wine writes the zones there under Software\\Microsoft\\Windows NT\\CurrentVersion\\
Time Zones as Windows has them - the rules now ("TZI") and those of single
years ("Dynamic DST").  Years with the same rules are one row here.
"""
import re, struct, sys

t = open(sys.argv[1], encoding="latin-1").read().replace(",\\\n  ", ",")
Z = {}
hx = lambda v: bytes(int(x, 16) for x in v[4:].split(","))
for m in re.finditer(r'^\[Software\\\\Microsoft\\\\Windows NT\\\\CurrentVersion\\\\Time Zones\\\\([^\]\\]+)(\\\\Dynamic DST)?\] \d+\n(.*?)(?=^\[)', t, re.M | re.S):
    z = Z.setdefault(m[1], {"dyn": {}})
    for k, v in re.findall(r'^"([^"]*)"=(.*)$', m[3], re.M):
        if m[2]:
            if k.isdigit():
                z["dyn"][int(k)] = hx(v)
        elif k == "TZI":
            z["tzi"] = hx(v)
        else:
            z[k] = v.strip('"')


def rule(b):
    """bias, daylight bias, ten bytes: month, weekday, week, hour, minute of the change to standard time, then to daylight time"""
    bias, sb, db = struct.unpack_from("<iii", b)
    out = []
    for at in (12, 28):
        y, mo, wd, d, h, mi, s, ms = struct.unpack_from("<8H", b, at)
        assert not y and not sb and ((s, ms) == (0, 0) or (h, mi, s, ms) == (23, 59, 59, 999)), b.hex()
        out += [mo, wd, d, h, mi]
    return "%d, %d, { %s }" % (bias, db, ",".join(map(str, out)))


rows, dyn = [], []
for n, z in sorted(Z.items()):
    ys, at, last = sorted(z["dyn"]), len(dyn), None
    assert ys == list(range(ys[0], ys[-1] + 1)) if ys else True
    for y in ys:
        if z["dyn"][y] != last:
            last = z["dyn"][y]
            dyn.append("{ %d, %s }" % (y, rule(last)))
    std = z["Std"] if z["Std"] != n else ""
    assert z["Dlt"] == (std or n.replace("Standard", "Daylight")), n
    rows.append('{ "%s", "%s", "%s", %s, %d, %d, %d }' % (n, std, z["Display"].replace('"', '\\"'), rule(z["tzi"]), at, len(dyn) - at, ys[-1] if ys else 0))
print("""/* shimtz.h - the time zones of today's Windows (for shimapi214.c); written by tools/mktz.py, do not edit
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * name of the zone and of its standard time (the daylight time's name has
 * "Daylight" for "Standard"), another name of the standard time, what is
 * shown, minutes west of Greenwich, minutes more in daylight time, the two
 * rules (month, weekday, week, hour, minute), its rows in the table of years:
 * the first, how many, the last year. */
static const struct { const char *name, *std, *shown; short bias, dlt; unsigned char r[10]; short at, n, last; } ZONES_TZ[] = {""")
print(",\n".join("    " + r for r in rows) + "\n};")
print("/* from this year on: */\nstatic const struct { short year, bias, dlt; unsigned char r[10]; } YEARS_TZ[] = {")
for i in range(0, len(dyn), 4):
    print("    " + ", ".join(dyn[i:i + 4]) + ("," if i + 4 < len(dyn) else ""))
print("};")
