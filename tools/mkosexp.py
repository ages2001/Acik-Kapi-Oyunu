#!/usr/bin/env python3
# mkosexp.py - build tools/osexp/<os>.gz (the export tables simrex.py and
# tiercheck.py check against) from a directory of a system's DLLs
# by the Retro Driver Consortium (initial development: ages2001)
#
#     mkosexp.py <os-name> <dir-with-system32-files>
#
# One line per file: "<dll> <export> ... #<ordinal>=<name> ... #<ordinal>".
import gzip, os, sys
import pefile

def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__ or "usage: mkosexp.py <os> <dir>")
    osn, d = sys.argv[1], sys.argv[2]
    pefile.MAX_SYMBOL_EXPORT_COUNT = 0x10000
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "osexp", osn + ".gz")
    n = 0
    with gzip.open(out, "wt") as fh:
        for f in sorted(os.listdir(d), key=str.lower):
            p = os.path.join(d, f)
            try:
                pe = pefile.PE(p, fast_load=True)
                pe.parse_data_directories([pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
            except Exception:
                continue
            toks = []
            for e in getattr(getattr(pe, "DIRECTORY_ENTRY_EXPORT", None), "symbols", []):
                if e.name:
                    toks.append("#%d=%s" % (e.ordinal, e.name.decode("latin1")))
                    toks.append(e.name.decode("latin1"))
                else:
                    toks.append("#%d" % e.ordinal)
            fh.write(f.lower() + " " + " ".join(toks) + "\n")
            n += 1
    print(out, n, "files")

if __name__ == "__main__":
    main()
