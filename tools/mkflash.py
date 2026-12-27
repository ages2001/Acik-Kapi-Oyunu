#!/usr/bin/env python3
"""mkflash.py - assemble the FLASH32 / FLASH10 RetroExtender packages

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkflash.py FLASHWIN_DIR WINSIMD_DIR OUT_DIR

FLASHWIN_DIR  a checkout of ages2001/FLASHWIN (BIN/SETUP/FP32SET.EXE, ...)
WINSIMD_DIR   a checkout of ages2001/WINSIMD  (BIN/i386, BIN/9x)
OUT_DIR       receives FLASH32/ and FLASH10/, each a complete package folder:

    REXSETUP.EXE REXUNINS.EXE REXCFG.EXE   universal x86 REX (NT 3.1 -> XP, 9x)
    REXPKG.INI PACKS.INI                   from packages/<id>/
    FP32.EXE APP\\FP32.EXE F32*.DLL ...    the player tree (FLASHWIN payload)
    FP32.ICO FP32U.ICO FP3216.ICO ...      app + red-X uninstall icons
    WINSIMD\\                              WINSIMD.EXE/.SYS/.VXD, WINSINFO.EXE

The player tree is taken from FLASHWIN's installer payload table (FKP1
trailer); every entry's CRC-32 is verified.  Nothing in the Adobe binaries or
the FLASHWIN proxies is modified.
"""
import os
import shutil
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
FKP_MAGIC = 0x31504B46
EDITIONS = (("FLASH32", "FP32SET.EXE", "FP32"), ("FLASH10", "FP10SET.EXE", "FP10"))
REX_FILES = ("REXSETUP.exe", "REXUNINS.exe", "REXCFG.exe")
WINSIMD_FILES = (("i386", "WINSIMD.EXE"), ("i386", "WINSIMD.SYS"),
                 ("i386", "WINSINFO.EXE"), ("9x", "WINSIMD.VXD"))


def unpack_fkp(exe, out):
    data = open(exe, "rb").read()
    magic, base, count = struct.unpack("<III", data[-12:])
    if magic != FKP_MAGIC:
        raise SystemExit("%s: no FKP1 payload table" % exe)
    names = []
    for i in range(count):
        raw, off, size, crc = struct.unpack_from("<16sIII", data, base + i * 28)
        name = raw.split(b"\0")[0].decode("ascii")
        blob = data[base + off:base + off + size]
        if zlib.crc32(blob) & 0xFFFFFFFF != crc:
            raise SystemExit("%s: CRC mismatch on %s" % (exe, name))
        dst = os.path.join(out, *name.split("\\"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as fh:
            fh.write(blob)
        names.append(name)
    return names


def build(flashwin, winsimd, outdir):
    for pkg, setup, base in EDITIONS:
        dst = os.path.join(outdir, pkg)
        shutil.rmtree(dst, ignore_errors=True)
        os.makedirs(dst)
        names = unpack_fkp(os.path.join(flashwin, "BIN", "SETUP", setup), dst)
        for f in ("REXPKG.INI", "PACKS.INI"):
            shutil.copy(os.path.join(ROOT, "packages", pkg, f), dst)
        for f in REX_FILES:
            shutil.copy(os.path.join(ROOT, "bin", "x86", f), os.path.join(dst, f.upper()))
        ws = os.path.join(dst, "WINSIMD")
        os.makedirs(ws)
        for sub, f in WINSIMD_FILES:
            shutil.copy(os.path.join(winsimd, "BIN", sub, f), ws)
        subprocess.run([sys.executable, os.path.join(HERE, "mkappico.py"),
                        os.path.join(dst, base + ".EXE"), dst, base], check=True)
        for f in os.listdir(dst):
            if f.startswith("_") and f.endswith(".png"):
                os.remove(os.path.join(dst, f))
        lic = os.path.join(flashwin, "LICENSE")
        if os.path.isfile(lic):
            shutil.copy(lic, os.path.join(dst, "FLASHWIN.LIC"))
        print("%s: %d player files + REX + WINSIMD -> %s" % (pkg, len(names), dst))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(2)
    build(*sys.argv[1:])
