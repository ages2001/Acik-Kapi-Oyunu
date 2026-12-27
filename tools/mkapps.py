#!/usr/bin/env python3
"""mkapps.py - make RetroExtender's APPS folder (descriptions of known programs)

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkapps.py OUT_DIR [PACKAGES_DIR]

For every package description in PACKAGES_DIR (default: packages/) that has a
REXPKG.INI, writes OUT_DIR/<ID>/ with

    REXPKG.INI   the description itself (AppExe, Version, [RetroExtender]
                 CompatMode / Env / ChildArgs / Neuter / PebFix / OnlyOn.*)
    FILES.INI    [Files] <n>=<path of a settings file inside the program's folder>
    F<n>.DAT     that file's content

REXLDR reads these for programs that were installed by their own installers
(src/loader/rexldr.c, "known programs"): a program in whose folder a
description's AppExe is found gets that description's settings.  Settings
files are the files in the package's sub-folders (defaults/, distribution/);
the names here are 8.3 so the folder can live on any file system.  RetroExtender's
own package (REX) is not a program description and is left out.  All text
files are written with the line ends they have.
"""
import os
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    pk = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "packages")
    os.makedirs(out, exist_ok=True)
    count = 0
    for name in sorted(os.listdir(pk)):
        src = os.path.join(pk, name)
        ini = os.path.join(src, "REXPKG.INI")
        if not os.path.isfile(ini) or name.upper() == "REX":
            continue
        if len(name) > 8:
            sys.exit("package id longer than 8 characters: " + name)
        dst = os.path.join(out, name.upper())
        os.makedirs(dst, exist_ok=True)
        shutil.copy(ini, os.path.join(dst, "REXPKG.INI"))
        files = []
        for base, dirs, fs in os.walk(src):
            rel = os.path.relpath(base, src)
            if rel == ".":
                dirs[:] = sorted(d for d in dirs if d.lower() != "src")
                continue                      # the package's own files: REXPKG.INI, PACKS.INI, icons
            dirs.sort()
            for f in sorted(fs):
                files.append(os.path.join(rel, f))
        lines = ["; settings files of this program - written by tools/mkapps.py", "[Files]"]
        for n, rel in enumerate(files, 1):
            shutil.copy(os.path.join(src, rel), os.path.join(dst, "F%d.DAT" % n))
            lines.append("%d=%s" % (n, rel.replace("/", "\\")))
        with open(os.path.join(dst, "FILES.INI"), "w", newline="\r\n") as fh:
            fh.write("\n".join(lines) + "\n")
        count += 1
    print("mkapps: %d program descriptions -> %s" % (count, out))


if __name__ == "__main__":
    main()
