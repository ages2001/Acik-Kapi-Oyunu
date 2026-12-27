#!/usr/bin/env python3
"""netsrc.py - fetch the mbed TLS sources REXNET.DLL is built from

by the Retro Driver Consortium (initial development: ages2001)

    python3 -I tools/netsrc.py mbedtls VERSION OUT_DIR

The release archives of mbed TLS are GitHub release assets.  Where those
cannot be reached this script takes the same files one by one from the
release's tag (raw.githubusercontent.com/Mbed-TLS/mbedtls/mbedtls-VERSION):
the sources library/Makefile names, and every header they include, found by
following the #include lines.  OUT_DIR/FILES.TXT lists each file with its
SHA-256.  Files that are there already are not fetched again.
"""
import hashlib
import os
import re
import sys
import urllib.request

BASE = "https://raw.githubusercontent.com/Mbed-TLS/mbedtls/mbedtls-%s/%s"


def get(ver, path, out):
    dst = os.path.join(out, path)
    if os.path.isfile(dst):
        return open(dst, "rb").read()
    try:
        with urllib.request.urlopen(BASE % (ver, path), timeout=60) as r:
            data = r.read()
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return None
        raise
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    open(dst, "wb").write(data)
    return data


def main():
    if len(sys.argv) != 4 or sys.argv[1] != "mbedtls":
        sys.exit(__doc__)
    ver, out = sys.argv[2], sys.argv[3]
    mk = get(ver, "library/Makefile", out)
    if mk is None:
        sys.exit("no such version: " + ver)
    get(ver, "LICENSE", out)
    objs = sorted(set(re.findall(r"^\s+(\w+)\.o\b", mk.decode(), re.M)))
    todo = ["library/%s.c" % o for o in objs]
    done, missing = {}, set()
    while todo:
        p = todo.pop()
        if p in done or p in missing:
            continue
        d = get(ver, p, out)
        if d is None:
            missing.add(p)
            continue
        done[p] = hashlib.sha256(d).hexdigest()
        for inc in re.findall(rb'^\s*#\s*include\s+["<]([\w./-]+)[">]', d, re.M):
            inc = inc.decode()
            here = os.path.dirname(p)
            for cand in ("%s/%s" % (here, inc), "include/" + inc, "library/" + inc):
                cand = os.path.normpath(cand)
                if cand in done or cand in todo:
                    break
                if cand in missing:
                    continue
                if get(ver, cand, out) is not None:
                    todo.append(cand)
                    break
                missing.add(cand)
    with open(os.path.join(out, "FILES.TXT"), "w") as f:
        for p in sorted(done):
            f.write("%s  %s\n" % (done[p], p))
    print("mbed TLS %s: %d files in %s" % (ver, len(done), out))


if __name__ == "__main__":
    main()
