#!/usr/bin/env python3
"""mkvcrt.py - the Visual C++ runtime DLLs RetroExtender places beside a program

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkvcrt.py [AIO_EXE] [OUT_DIR] [VC6_EXE]

    AIO_EXE  default runtime/vcredist/VisualCppRedist_AIO_x86_x64.exe
             (abbodi1406/vcredist, fetched by tools/fetchpacks.sh)
    OUT_DIR  default runtime/vcrt
    VC6_EXE  default runtime/vcredist/VC6RedistSetup_deu.exe, Microsoft's
             redistributable of Visual C++ 6.0 SP6 (download.microsoft.com;
             the DLLs in it have no language)

Takes the 32-bit runtime DLLs of every Visual C++ version from 2002 to the
newest (CRT, C++ library, MFC, ATL, OpenMP, concurrency, C++ AMP), Visual
Basic 4 and 5 and the Universal CRT (ucrtbase.dll) out of the all-in-one
redistributable, and MFC42.DLL, MFC42U.DLL, MSVCP60.DLL and MSVCIRT.DLL -
which every Windows from 98 / 2000 on has, but Windows NT 3.x and 95 do not -
out of Microsoft's, as files under 8.3 names, with VCRT.INI:

    [copy]
    vcruntime140.dll=VCRUN140.DLL

REXLDR puts a DLL a program imports and the system lacks beside the program
under the 8.3 name and points the program's import at it (src/loader/
rexldr.c, deploy_vcrt) - on Windows NT 3.x, 95 and every system that has
no Windows Installer for the redistributables' own setup.  The files are
Microsoft's redistributable runtime files, used app-locally as the Visual
C++ redistributable licence allows; they are not in the source tree.

Packaged programs of Windows 8 and later bring these DLLs as a framework
package of their own (Microsoft.VCLibs.140.00) under other names,
vcruntime140_app.dll ...; the desktop files have the same functions and more
(compared for what ANGLE's UWP build asks), so these names lead to them.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

# (folder in the AIO, in order of preference: the newest first)
SOURCES = ["2026/x86/System", "2022/x86/System", "2013/x86/System", "2012/x86/Win/System",
           "2010/x86/Win/System", "2008/x86/Windows/winsxs", "2005/x86/Windows/winsxs", "vbc/SYSTEM"]
KEEP = re.compile(r"^(msvc[rpmi]\d+u?|msvcrt\d+|msvcp140_[a-z0-9_]+|vcruntime140(_[a-z0-9]+)?|concrt140|vcomp\d*|vccorlib\d+|"
                  r"vcamp\d+|mfc\d+u?|mfcm\d+u?|atl\d+|msvbvm\d+|vb40032|ucrtbase)\.dll$", re.I)
VC6 = ("mfc42.dll", "mfc42u.dll", "msvcp60.dll", "msvcirt.dll")


def short_name(name, used):
    base, ext = os.path.splitext(name)
    if len(base) <= 8 and "_" not in base and name.upper() not in used:
        return name.upper()
    stem = re.sub(r"[^A-Za-z0-9]", "", base).upper()
    # vcruntime140 -> VCRUN140, msvcp140_atomic_wait -> MSVCP14A ...
    digits = re.findall(r"\d+", base)
    d = digits[0] if digits else ""
    for cut in range(8 - len(d), 0, -1):
        cand = (stem[:cut] + d)[:8]
        tail = re.sub(r"^[a-z]+\d+_?", "", base.lower())
        if tail:
            cand = (stem[:max(1, 8 - len(d) - 1)] + d)[:7] + tail[0].upper()
        c = cand + ".DLL"
        n = 1
        while c in used:
            c = cand[:7] + str(n) + ".DLL"
            n += 1
        return c
    raise SystemExit("no short name for " + name)


def main():
    aio = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "runtime", "vcredist", "VisualCppRedist_AIO_x86_x64.exe")
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "runtime", "vcrt")
    vc6 = sys.argv[3] if len(sys.argv) > 3 else os.path.join(os.path.dirname(os.path.abspath(aio)), "VC6RedistSetup_deu.exe")
    tmp = tempfile.mkdtemp()
    try:
        subprocess.run(["7z", "x", "-y", "-o" + tmp, aio, "20*/x86/*", "ucrt/x86_microsoft-windows-ucrt_*", "vbc/SYSTEM/*.dll"],
                       check=True, stdout=subprocess.DEVNULL)
        found = {}
        if os.path.exists(vc6):                          # a cabinet in a program, twice
            subprocess.run(["7z", "e", "-y", "-o" + os.path.join(tmp, "vc6"), vc6, "vcredist.exe"], check=True, stdout=subprocess.DEVNULL)
            subprocess.run(["7z", "e", "-y", "-o" + os.path.join(tmp, "vc6"), os.path.join(tmp, "vc6", "vcredist.exe"), *VC6], check=True, stdout=subprocess.DEVNULL)
            for f in VC6:
                found[f] = os.path.join(tmp, "vc6", f)
        else:
            print("no %s: MFC42.DLL, MFC42U.DLL, MSVCP60.DLL and MSVCIRT.DLL are left out" % vc6)
        for src in SOURCES:
            base = os.path.join(tmp, *src.split("/"))
            for dp, _, fs in os.walk(base):
                for f in fs:
                    if KEEP.match(f) and f.lower() not in found:
                        found[f.lower()] = os.path.join(dp, f)
        # the Universal CRT of Windows 7 SP1 (KB3118401), the oldest the package has
        ucrt = sorted(d for d in os.listdir(os.path.join(tmp, "ucrt")) if "6.1." in d)
        if ucrt:
            found["ucrtbase.dll"] = os.path.join(tmp, "ucrt", ucrt[0], "ucrtbase.dll")
        shutil.rmtree(out, ignore_errors=True)
        os.makedirs(out)
        used = set()
        lines = ["; Visual C++ runtime DLLs (6.0 - newest) and the Universal CRT, Microsoft's",
                 "; redistributable files from abbodi1406's VisualCppRedist AIO and Microsoft's",
                 "; own of Visual C++ 6.0 SP6, for programs on systems without them.  REXLDR",
                 "; copies a DLL a program imports beside it under the 8.3 name and points the",
                 "; import at it.  by the Retro Driver Consortium (initial development: ages2001)", "[copy]"]
        for name in sorted(found):
            s = short_name(name, used)
            used.add(s)
            shutil.copy(found[name], os.path.join(out, s))
            lines.append("%s=%s" % (name, s))
            if re.match(r"^(msvcp1[24]0(_[12])?|msvcr120|vcruntime140|vccorlib1[24]0|concrt140|vcamp140|vcomp140)\.dll$", name):
                lines.append("%s_app.dll=%s" % (name[:-4], s))       # packaged programs (UWP) name the same files so
        with open(os.path.join(out, "VCRT.INI"), "w", newline="\r\n") as fh:
            fh.write("\n".join(lines) + "\n")
        print("%s: %d DLLs" % (out, len(found)))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
