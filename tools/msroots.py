#!/usr/bin/env python3
"""msroots.py - the root certificates Windows trusts for signed programs

by the Retro Driver Consortium (initial development: ages2001)

    python3 -I tools/msroots.py ROOTSTORE.C AUTHROOT.STL CERTDATA.TXT OUT.BIN

A Windows of any age knows Microsoft's own roots and those of the companies
that sold certificates for signing programs (VeriSign, Thawte, GlobalSign ...).
Mozilla's list (mkroots.py) is one for web servers and has few of them, so
that WinVerifyTrust called Microsoft's own files not trustworthy (the set-up
of .NET Framework 4.0: 0x800B010B).

ROOTSTORE.C   dlls/crypt32/rootstore.c of Wine: Microsoft's five roots
AUTHROOT.STL  Microsoft's list of trusted roots, in authrootstl.cab of
              http://ctldl.windowsupdate.com/msdownload/update/v3/static/trustedr/en/
              Its signature is checked against Microsoft's root of 2010 (the
              openssl program is needed), each certificate against the SHA-1
              number in the list.  Taken are the roots for signing programs
              and for time stamps that Mozilla's list has not, of the
              companies in WHO (the list has 200 more, mostly of states).
OUT.BIN       records as mkroots.py writes them; the highest bit of the date
              says "for signed programs and time stamps only"
"""
import calendar
import hashlib
import re
import struct
import subprocess
import sys
import tempfile
import time
import urllib.request

URL = "http://ctldl.windowsupdate.com/msdownload/update/v3/static/trustedr/en/%s.crt"
CODE = 0x80000000
WHO = ("verisign symantec thawte geotrust equifax rsa digicert globalsign entrust comodo usertrust addtrust utn sectigo startcom wosign go daddy|starfield|"
       "certum unizeto ssl.com baltimore gte cybertrust quovadis verizon trustwave securetrust microsoft swisssign network solutions|america online|valicert "
       "identrust dst twca harica actalis buypass certigna t-telesec deutsche telekom|telesec secom certplus keynectis xramp affirmtrust")
WHO = [w for x in WHO.split("|") for w in ([x.strip()] if x.strip() in ("network solutions", "america online", "deutsche telekom", "starfield") else x.split())] + ["go daddy"]
EPOCH = 11644473600


def tlv(b, p=0):
    """tag, start and end of the contents, start of what follows"""
    t, n, p = b[p], b[p + 1], p + 2
    if n & 0x80:
        k = n & 0x7F
        n, p = int.from_bytes(b[p:p + k], "big"), p + k
    return t, p, p + n


def kids(b):
    p, r = 0, []
    while p < len(b):
        t, s, e = tlv(b, p)
        r.append((t, b[s:e], b[p:e]))
        p = e
    return r


def oid(b):
    r, v = [b[0] // 40, b[0] % 40], 0
    for x in b[1:]:
        v = v << 7 | x & 0x7F
        if not x & 0x80:
            r.append(v)
            v = 0
    return ".".join(map(str, r))


def content(stl):
    """the list inside the signed message"""
    sd = kids(kids(kids(stl)[0][1])[1][1])[0][1]
    for t, c, _ in kids(sd):
        k = kids(c) if t == 0x30 else []
        if k and k[0][0] == 6 and oid(k[0][1]) == "1.3.6.1.4.1.311.10.1":
            return kids(k[1][1])[0][1]
    sys.exit("no certificate trust list in it")


def filetime(b):
    return struct.unpack("<Q", b)[0] // 10000000 - EPOCH


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    own = {}
    for m in re.finditer(r"static const BYTE (\w+)\[\] ?= ?\{(.*?)\};", open(sys.argv[1]).read(), re.S):
        d = bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{1,2})", m[2]))
        if d[:1] == b"\x30" and "root" in m[1] or m[1] == "authenticode":
            own[m[1]] = d
    stl = open(sys.argv[2], "rb").read()
    with tempfile.TemporaryDirectory() as t:
        open(t + "/r.der", "wb").write(own["rootcertauthority2010"])
        subprocess.run(["openssl", "x509", "-inform", "DER", "-in", t + "/r.der", "-out", t + "/r.pem"], check=True)
        open(t + "/c", "wb").write(content(stl))          # (what is signed: the list without its tag and length)
        r = subprocess.run(["openssl", "smime", "-verify", "-inform", "DER", "-in", sys.argv[2], "-content", t + "/c", "-CAfile", t + "/r.pem", "-purpose", "any", "-binary", "-out", t + "/o"],
                           capture_output=True, text=True)
        if r.returncode:
            sys.exit("the list's signature is not right:\n" + r.stderr)
    sys.path.insert(0, __file__.rsplit("/", 1)[0] if "/" in __file__ else ".")
    import mkroots
    moz, tr = set(), {}
    obj = list(mkroots.objects(open(sys.argv[3], encoding="utf-8").read()))
    for o in obj:
        if o.get("CKA_CLASS") == "CKO_NSS_TRUST":
            tr[o.get("CKA_CERT_SHA1_HASH")] = o.get("CKA_TRUST_SERVER_AUTH")
    for o in obj:                                       # (those mkroots.py takes)
        if o.get("CKA_CLASS") == "CKO_CERTIFICATE" and tr.get(hashlib.sha1(o["CKA_VALUE"]).digest()) == "CKT_NSS_TRUSTED_DELEGATOR":
            moz.add(hashlib.sha1(o["CKA_VALUE"]).digest())
    out, n = b"", 0

    def add(der, date):
        nonlocal out, n
        out += struct.pack("<II", len(der), date) + der + b"\0" * (-len(der) % 4)
        n += 1

    for d in own.values():
        add(d, 0)
    have = {hashlib.sha1(d).digest() for d in own.values()} | moz
    entries = [k for t, c, _ in kids(content(stl)) if t == 0x30 for k in kids(c) if k[0] == 0x30 and kids(k[1])[0][0] == 4]
    for _, e, _ in entries:
        k = kids(e)
        h, prop = k[0][1], {}
        for _, a, _ in kids(k[1][1]) if len(k) > 1 else []:
            q = kids(a)
            prop[oid(q[0][1])] = kids(q[1][1])[0][1]
        eku = {oid(x[1]) for x in kids(kids(prop["1.3.6.1.4.1.311.10.11.9"])[0][1])} if "1.3.6.1.4.1.311.10.11.9" in prop else set()
        name = prop.get("1.3.6.1.4.1.311.10.11.11", b"").decode("utf-16-le", "replace").strip("\0")
        gone = prop.get("1.3.6.1.4.1.311.10.11.104")
        before = prop.get("1.3.6.1.4.1.311.10.11.126")
        if h in have or not eku & {"1.3.6.1.5.5.7.3.3", "1.3.6.1.5.5.7.3.8"} or gone is not None and not gone and not before:
            continue                                    # (withdrawn altogether; with a date: only for what was issued later)
        if not any(re.search(r"\b" + re.escape(w), name.lower()) for w in WHO if w not in ("go", "daddy", "network", "solutions", "america", "online", "deutsche", "telekom")):
            continue
        try:
            der = urllib.request.urlopen(URL % h.hex().upper(), timeout=60).read()
        except OSError as x:
            print("not to be had:", name, h.hex(), x)
            continue
        if hashlib.sha1(der).digest() != h:
            sys.exit("not the certificate of the list: " + name)
        add(der, CODE | (max(1, filetime(before)) & 0x7FFFFFFF if before and len(before) == 8 else 0))
        print("%-60s %s%s" % (name[:60], h.hex()[:12], time.strftime("  issued before %Y-%m-%d", time.gmtime(filetime(before))) if before and len(before) == 8 else ""))
    open(sys.argv[4], "wb").write(out)
    print("%d roots, %d bytes" % (n, len(out)))


if __name__ == "__main__":
    main()
