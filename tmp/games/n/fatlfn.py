#!/usr/bin/env python3
# fatlfn.py SRC DST : copy tree SRC to DST with 8.3 upper-case names and REX's _REXLFN.TXT maps  (own copy: 8.3 names in small letters are written down as well, as REX does)
import os, re, shutil, sys
def is83(n):
    return re.fullmatch(r"[^\s.\"*+,/:;<=>?\[\]|\\\x80-\uffff]{1,8}(\.[^\s.\"*+,/:;<=>?\[\]|\\\x80-\uffff]{1,3})?", n) is not None
def short(n, used):
    if is83(n) and n.upper() not in used: return n.upper(), False
    b, _, e = n.rpartition('.')
    if not b: b, e = n, ''
    b = re.sub(r"[ .]", "", b); b = re.sub(r"[^A-Za-z0-9_$~!#%&'()@^`{}-]", "_", b).upper(); e = re.sub(r"[^A-Za-z0-9_-]", "_", e).upper()[:3]
    i = 1
    while True:
        s = b[:8 - 1 - len(str(i))] + "~%d" % i + ("." + e if e else "")
        if s not in used: return s, True
        i += 1
def go(s, d):
    os.makedirs(d, exist_ok=True); used = set(); m = []
    names = sorted(os.listdir(s), key=lambda n: (not is83(n), n))
    for n in names:
        sn, lg = short(n, used); used.add(sn)
        if lg or n != sn: m.append("%s\t%s\r\n" % (sn, n))
        p, q = os.path.join(s, n), os.path.join(d, sn)
        if os.path.isdir(p): go(p, q)
        else: shutil.copyfile(p, q)
    if m: open(os.path.join(d, "_REXLFN.TXT"), "w", newline="").write("".join(m))
go(sys.argv[1], sys.argv[2])
