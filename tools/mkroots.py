#!/usr/bin/env python3
"""mkroots.py - Mozilla's list of root certificates, in the form REXNET.DLL carries

by the Retro Driver Consortium (initial development: ages2001)

    python3 -I tools/mkroots.py certdata.txt OUT.BIN [CODEROOT.BIN]

certdata.txt is the source of the list Firefox and NSS use
(security/nss/lib/ckfw/builtins/certdata.txt of the Firefox sources).  Taken
are the certificates Mozilla trusts for web servers
(CKA_TRUST_SERVER_AUTH = CKT_NSS_TRUSTED_DELEGATOR).  Where Mozilla limits the
trust to certificates issued before a date (CKA_NSS_SERVER_DISTRUST_AFTER),
that date goes with the root and REXNET's chain check honours it.

OUT.BIN:  "RNR1", number of roots, then for each: length of the certificate,
the date (seconds since 1970, 0 = none), the certificate (DER), filled up to
a multiple of four bytes.  All numbers little-endian, 32 bits.

CODEROOT.BIN (src/net, made by msroots.py): records of the same form, put behind
them - Microsoft's own roots, and roots for signed programs (highest bit of the
date).
"""
import calendar
import hashlib
import re
import struct
import sys


def objects(text):
    """each object as {attribute: value} (octal blocks as bytes)"""
    obj, key, oct_ = {}, None, None
    for line in text.splitlines():
        if oct_ is not None:
            if line.strip() == "END":
                obj[key] = bytes(oct_)
                oct_ = None
            else:
                oct_ += bytes(int(x, 8) for x in re.findall(r"\\([0-7]{3})", line))
            continue
        w = line.split(None, 2)
        if not w or line.startswith("#"):
            continue
        if w[0] == "CKA_CLASS":
            if obj:
                yield obj
            obj = {}
        if w[0].startswith("CKA_") and len(w) > 1:
            key = w[0]
            if w[1] == "MULTILINE_OCTAL":
                oct_ = bytearray()
            else:
                obj[key] = w[2].strip() if len(w) > 2 else ""
    if obj:
        yield obj


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    certs, trust = [], {}
    for o in objects(open(sys.argv[1], encoding="utf-8").read()):
        if o.get("CKA_CLASS") == "CKO_CERTIFICATE":
            certs.append(o)
        elif o.get("CKA_CLASS") == "CKO_NSS_TRUST":
            trust[o.get("CKA_CERT_SHA1_HASH")] = o.get("CKA_TRUST_SERVER_AUTH")
    out, names, limited = b"", [], 0
    for c in certs:
        der = c["CKA_VALUE"]
        if trust.get(hashlib.sha1(der).digest()) != "CKT_NSS_TRUSTED_DELEGATOR":
            continue
        after = 0
        d = c.get("CKA_NSS_SERVER_DISTRUST_AFTER")
        if isinstance(d, bytes):
            s = d.decode("ascii")                      # YYMMDDhhmmssZ
            after = calendar.timegm((2000 + int(s[0:2]), int(s[2:4]), int(s[4:6]), int(s[6:8]), int(s[8:10]), int(s[10:12])))
            limited += 1
        out += struct.pack("<II", len(der), after) + der + b"\0" * (-len(der) % 4)
        names.append(c.get("CKA_LABEL", "").strip('"'))
    if len(names) < 100:
        sys.exit("only %d roots found - is this certdata.txt?" % len(names))
    more, p, k = open(sys.argv[3], "rb").read() if len(sys.argv) > 3 else b"", 0, 0
    while p < len(more):
        p, k = p + 8 + (struct.unpack_from("<I", more, p)[0] + 3 & ~3), k + 1
    out += more
    names += ["for signed programs"] * k
    open(sys.argv[2], "wb").write(b"RNR1" + struct.pack("<I", len(names)) + out)
    print("%d roots (%d with a date limit), %d bytes" % (len(names), limited, len(out) + 8))


if __name__ == "__main__":
    main()
