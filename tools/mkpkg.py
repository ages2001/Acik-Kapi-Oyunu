#!/usr/bin/env python3
"""mkpkg.py - assemble a RetroExtender package folder from an app payload

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkpkg.py RECIPE_DIR PAYLOAD_DIR OUT_DIR ICON_EXE ICON_BASE
                           [--rex FILE ...] [--winsimd WINSIMD_DIR] [--rxa]
                           [--rosrt REACTOS_DLL_DIR] [--rosrt-need DLL=EXPORT]...
                           [--fatwin FATWIN_DIR] [--fonts FONT_DIR] [--dwrite DWRITE_DIR]
                           [--net NET_DIR]
                           [--ucrt UCRT_DIR] [--vcrt VCRT_DIR]

RECIPE_DIR   packages/<id>/ (REXPKG.INI, optional PACKS.INI and pack folders)
PAYLOAD_DIR  the application's own files, copied unchanged
ICON_EXE     the executable whose icon becomes the shortcut icon
ICON_BASE    <= 5 chars: writes BASE.ICO, BASEU.ICO (red X), BASE16/BASEU16

REX runtime copied from bin/x86: REXSETUP, REXUNINS, REXCFG, REXSHIM, REXUNI,
REXCORE, REXDX (override with --rex); --sys adds REXLDR and REXK.SYS for a program
that loads a kernel driver of its own (REXLDR /PREPSYS binds it).  --winsimd puts the WINSIMD runtime pack
(BIN/i386 WINSIMD.EXE/.SYS, WINSINFO.EXE, BIN/9x WINSIMD.VXD of an ages2001/
WINSIMD release) into OUT_DIR/winsimd/ for a PACKS.INI that lists "winsimd".  Nothing in the payload is modified here -
patching happens on the target machine, at install time, by REXSETUP.

--fatwin puts the FATWIN file system driver (Retro Driver Consortium, GPLv2;
runtime/fatwin or an unpacked FATWIN release) into OUT_DIR/FATWIN/: on Windows
NT 3.1, whose own FAT driver keeps 8.3 names only, REXSETUP asks whether to
install it when neither FATWIN nor its older version FATNT is there (see
docs/NT31-NOTES.md).  No other system is asked, or gets the folder.

--rosrt puts the ReactOS runtime DLLs (LGPL; from a ReactOS release, see
tools/fetchpacks.sh) into OUT_DIR/ROSRT/ with ROSRT.INI: REXSETUP copies each
next to the program only on hosts that lack it (or lack its listed export),
so NT 3.x / Windows 95 get comctl32 6, gdiplus, msimg32, usp10, shlwapi,
msvcrt and RichEdit 3+ (riched20 / msftedit: SF_USECODEPAGE, UTF-8 text in
Inno Setup's licence pages), while 2000 / XP keep their own.

--fonts puts the TrueType fonts of FONT_DIR (tools/fetchpacks.sh makes
runtime/fonts/: DejaVu, FreeSerif, WenQuanYi Zen Hei, with their licences)
into OUT_DIR/REXFONTS/.  On hosts older than Windows 2000 REXSHIM makes them
available while the program runs, so text in scripts the system has no font
for is drawn instead of boxes; nothing is installed into the system.

--dwrite puts REXDW.DLL (DirectWrite for Windows versions before Windows 7:
Wine's dwrite + FreeType, LGPL; tools/mkdwrite.sh makes runtime/dwrite/) next
to the program, with its licence texts in REXDW/.  A program that imports or
loads dwrite.dll then gets REXDW.DLL on hosts that have no DirectWrite; the
32-bit or the 64-bit build is chosen by ICON_EXE's machine type.

--net puts REXNET.DLL (WinINet, WinHTTP, URLMON, SChannel, certificates and
the CryptoAPI for Windows versions without them: Wine + mbed TLS + Mozilla's
root certificates; tools/mknet.sh makes runtime/net/) next to the program,
with its licence texts in REXNET/.  REXSHIM loads it when the program calls
the first of its functions; a system that has those DLLs keeps its own.

--ucrt puts the app-local Universal CRT (ucrtbase.dll and the
api-ms-win-crt-* / api-ms-win-core-* forwarders, Microsoft's redistributable
files; tools/fetchpacks.sh makes runtime/ucrt/ from the official Firefox ESR
installer, which carries them) next to ICON_EXE, for programs built with
VC++ 2015 or later that expect the system's UCRT (Windows 10, or KB2999226)
and do not bring it: REX serves the rest of what they need.  Files the
payload already has are kept as they are.

--vcrt puts the Visual C++ runtime DLLs of every version (tools/mkvcrt.py,
runtime/vcrt/) into OUT_DIR/VCRT/ with VCRT.INI: REXLDR places the ones a
program imports and the system lacks beside the program (8.3 names).

--rxa moves everything except REXSETUP.EXE, REXPKG.INI, PACKS.INI and the
icons into PAYLOAD.RXA (tools/mkrxa.py), so the package itself has only 8.3
names and installs from FAT / ISO 9660 media onto a long-name drive (Windows
NT 3.1: NTFS or HPFS).  Use it for programs with long file names, together
with LongNames=1 in REXPKG.INI.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
# (dll, export whose absence also calls for the ReactOS copy; for the ones of
# ROSRT_DEMAND several, with commas: NT 3.5's OLE32 has CoInitializeEx but no
# CoCreateFreeThreadedMarshaler, NT 3.51's the other way round, and NT 3.5's
# OPENGL32 is OpenGL 1.0, without glBindTexture)
ROSRT_SET = [("rpcrt4.dll", "NdrClientCall2"),
             ("comctl32.dll", "GetMUILanguage"), ("msvcrt.dll", ""), ("gdiplus.dll", ""),
             ("msimg32.dll", ""), ("usp10.dll", ""), ("shlwapi.dll", "SHAutoComplete"),
             ("imm32.dll", ""), ("riched20.dll", "RichEditANSIWndProc"), ("riched32.dll", ""), ("msftedit.dll", ""),
             ("ole32.dll", "CoInitializeEx,CoCreateFreeThreadedMarshaler"), ("oleaut32.dll", "VarBstrCat"), ("olepro32.dll", ""), ("cabinet.dll", ""), ("advpack.dll", ""), ("sxs.dll", ""), ("msi.dll", ""), ("mspatcha.dll", ""),
             ("windowscodecs.dll", ""), ("prntvpt.dll", ""),
             # Wine's: symbols, stacks, small dumps (Windows 2000's own and XP's know less: a program that asks them for more gets this one)
             ("dbghelp.dll", "SymSetSearchPathW,MiniDumpWriteDump"), ("imagehlp.dll", "SymInitialize"),
             # Wine's: accessibility, XML in a stream, code pages and languages by name
             ("oleacc.dll", ""), ("xmllite.dll", ""), ("mlang.dll", ""),
             ("uxtheme.dll", ""), ("hlink.dll", ""), ("rxsetup.dll", ""), ("atl.dll", ""), ("atl80.dll", ""), ("atl100.dll", ""), ("actxprxy.dll", ""), ("opengl32.dll", "glBindTexture"), ("glu32.dll", ""),
             # OpenGL 3.x for OPENGL32.DLL (tools/mkgl3.sh, not in the repository)
             ("rexgl3.dll", ""), ("rexgal3.dll", ""), ("rexgla.dll", ""),
             # DirectShow (REXSHIM batch 280 registers them on a system without)
             ("quartz.dll", ""), ("devenum.dll", ""), ("msdmo.dll", ""), ("rexmedia.dll", ""), ("qedit.dll", ""), ("qcap.dll", ""), ("amstream.dll", ""), ("qasf.dll", ""), ("wmvcore.dll", ""),
             # Video for Windows, the ACM, MCI's films (Windows NT 3.1 has an early MSVFW32 without MCIWnd, ICOpenFunction ...)
             ("avifil32.dll", ""), ("msvfw32.dll", "MCIWndCreateA"), ("msacm32.dll", ""), ("mciqtz32.dll", ""), ("rexdoor.dll", ""),
             # Wine's: the web browser control (Internet Explorer's window in a program: Delphi's TWebBrowser, set-ups made of HTML), the pages
             # (MSHTML, shown by the Gecko in GECKO\\: tools/mkgecko.sh) and their scripts
             ("ieframe.dll", ""), ("mshtml.dll", ""), ("jscript.dll", ""), ("vbscript.dll", ""),
             # Wine's: compiled HTML help files (.CHM): the window and HtmlHelp(), the file's inside for MSHTML (ms-its:)
             ("hhctrl.ocx", ""), ("itss.dll", ""),
             # Wine's (FAudio): the sound of DirectX's last issue, June 2010 (XAudio 2.7 and XACT 3.7 are COM classes), and Windows 8's XAudio 2.8
             ("xaudio2_7.dll", ""), ("xaudio2_8.dll", ""), ("xaudio2_9.dll", ""), ("x3daudio1_7.dll", ""), ("xapofx1_5.dll", ""), ("xactengine3_7.dll", ""),
             # Wine's: DirectMusic (GameMaker 8 plays its music with it, and calls a system without it one without sound)
             ("dmusic.dll", ""), ("dmsynth.dll", ""), ("dmime.dll", ""), ("dmloader.dll", ""), ("dmband.dll", ""), ("dmstyle.dll", ""), ("dmcompos.dll", ""), ("dmscript.dll", ""), ("dswave.dll", ""),
             # Wine's: what DxDiag knows (set-up programs ask it which DirectX there is)
             ("dxdiagn.dll", ""),
             # Wine's: the helper library of Direct3D 9 (games of 2004 to 2011 bring no copy: "install DirectX"), .X files, the HLSL compiler (VKD3D);
             # one file for all versions (ROSRT_FROM)
             ("d3dx9_43.dll", ""), ("d3dcompiler_47.dll", ""), ("d3dxof.dll", ""),
             # the running object table's server (REXSHIM batch 360 starts it)
             ("rxrpcss.dll", ""), ("rxmscor.dll", ""),
             # compound files with sectors of 4096 bytes, for an OLE32 that refuses them (REXSHIM batch 440)
             ("rxstg.dll", ""),
             # the view of a folder and the ExplorerBrowser control (src/wine/rxshview.c)
             ("rxshview.dll", "")]                             # (rxmscor: MSCOREE.DLL, packages/NETFX45 - never beside a program)
# RetroExtender's own, loaded by REXSHIM from there (Wine's language module: tools/mkwine.sh rexnls)
ROSRT_OWN = ["rexnls.dll", "rexdbcs.dat"]
# copied only beside a program that imports them, directly or through another
# of these (Windows Installer and COM: MBs each) - REXLDR deploy_rosrt - or
# into RetroExtender's RT\ when a program loads them at run time (REXLDR /RT)
ROSRT_DEMAND = ["rpcrt4.dll", "ole32.dll", "oleaut32.dll", "olepro32.dll", "riched32.dll", "cabinet.dll", "advpack.dll", "sxs.dll", "msi.dll", "mspatcha.dll",
                "windowscodecs.dll", "prntvpt.dll", "dbghelp.dll", "imagehlp.dll", "oleacc.dll", "xmllite.dll", "mlang.dll", "uxtheme.dll", "hlink.dll", "rxsetup.dll",
                "atl.dll", "atl80.dll", "atl100.dll", "actxprxy.dll", "opengl32.dll", "glu32.dll",
                "rexgl3.dll", "rexgal3.dll", "rexgla.dll",
                "quartz.dll", "devenum.dll", "msdmo.dll", "rexmedia.dll", "qedit.dll", "qcap.dll", "amstream.dll", "qasf.dll", "wmvcore.dll",
                "avifil32.dll", "msvfw32.dll", "msacm32.dll", "mciqtz32.dll", "rexdoor.dll", "ieframe.dll", "mshtml.dll", "jscript.dll", "vbscript.dll", "hhctrl.ocx", "itss.dll", "rxrpcss.dll", "rxmscor.dll", "rxstg.dll", "rxshview.dll",
                "xaudio2_7.dll", "xaudio2_8.dll", "xaudio2_9.dll", "x3daudio1_7.dll", "xapofx1_5.dll", "xactengine3_7.dll",
                "dmusic.dll", "dmsynth.dll", "dmime.dll", "dmloader.dll", "dmband.dll", "dmstyle.dll", "dmcompos.dll", "dmscript.dll", "dswave.dll", "dxdiagn.dll",
                "d3dx9_43.dll", "d3dcompiler_47.dll", "d3dxof.dll"]
# COM servers a system may lack: registered by REXLDR from <REX>\COM\ where the
# class (one of the DLL's) is not (src/loader/rexcom.c); ",name": registered
# with the DLL's bare name (it is beside each program that uses it)
ROSRT_COM = [("rxshview.dll", "{71F96385-DDD6-48D3-A0C1-AE06E8B055FB}"),
             ("msxml3.dll", "{F5078F32-C551-11D3-89B9-0000F81FE221}"),
             ("ole32.dll", "{00000320-0000-0000-C000-000000000046},name"),
             ("oleaut32.dll", "{00020420-0000-0000-C000-000000000046},name"),
             ("msi.dll", "{000C1090-0000-0000-C000-000000000046},name"),
             ("actxprxy.dll", "{B8DA6310-E19B-11D0-933C-00A0C90DCAA9}"),
             ("ieframe.dll", "{8856F961-340A-11D0-A96B-00C04FD705A2}"), ("mshtml.dll", "{25336920-03F9-11CF-8FD0-00AA00686F13}"),
             ("jscript.dll", "{F414C260-6AC0-11CF-B6D1-00AA00BBBB58}"), ("vbscript.dll", "{B54F3741-5B07-11CF-A4B0-00AA004A55E8}"),
             ("hhctrl.ocx", "{ADB880A6-D8FF-11CF-9377-00AA003B7A11}"), ("itss.dll", "{9D148291-B9C8-11D0-A4CC-0000F80149F6}"),
             ("xaudio2_7.dll", "{5A508685-A254-4FBA-9B82-9A24B00306AF}"),
             ("xactengine3_7.dll", "{BCC782BC-6492-4C22-8C35-F5D72FE73C6E}"),
             ("dmusic.dll", "{636B9F10-0C7D-11D1-95B2-0020AFDC7421}"), ("dmsynth.dll", "{58C2B4D0-46E7-11D1-89AC-00A0C9054129}"),
             ("dmime.dll", "{D2AC2881-B39B-11D1-8704-00600893B1BD}"), ("dmloader.dll", "{D2AC2892-B39B-11D1-8704-00600893B1BD}"),
             ("dmband.dll", "{79BA9E00-B6EE-11D1-86BE-00C04FBF8FEF}"), ("dmstyle.dll", "{D2AC288A-B39B-11D1-8704-00600893B1BD}"),
             ("dmcompos.dll", "{D2AC2890-B39B-11D1-8704-00600893B1BD}"), ("dmscript.dll", "{810B5013-E88D-11D2-8BC1-00600893B1B6}"),
             ("dswave.dll", "{8A667154-F9CB-11D2-AD8A-0060B0575ABC}"), ("dxdiagn.dll", "{A65B8071-3BFE-4213-9A5B-491DA4461CA7}")]
# type libraries a system may lack: registered by REXLDR from <REX>\COM\
ROSRT_TYPELIB = [("stdole2.tlb", "{00020430-0000-0000-C000-000000000046},2.0,OLE Automation"),
                 ("stdole32.tlb", "{00020430-0000-0000-C000-000000000046},1.0,OLE Automation"),
                 ("mshtml.tlb", "{3050F1C5-98B5-11CF-BB82-00AA00BDCE0B},4.0,Microsoft HTML Object Library")]
# servers whose registration only their own DllRegisterServer can write: the
# registry key (below HKEY_CLASSES_ROOT) that shows they are registered;
# REXCORE calls it once when the DLL is loaded and the key is not there.  GDI+
# finds the decoders of windowscodecs.dll through their registration.  (The key
# is one the DLL of ReactOS did not write - the reader of JPEG's APP1 block -
# so that Wine 11.0's registers itself where that one was before)
ROSRT_REGISTER = {"windowscodecs.dll": "CLSID\\{DDE33513-774E-4BCD-AE79-02F4ADFE62FC}\\InprocServer32",
                  "oleacc.dll": "CLSID\\{03022430-ABC4-11D0-BDE2-00AA001A1953}\\InprocServer32",
                  "mlang.dll": "CLSID\\{275C23E2-3747-11D0-9FEA-00AA003F8646}\\InprocServer32"}


# names that do not fit 8.3 (NT 3.1's FAT): the file's name here; importers are
# pointed at it, REXCORE looks it up when the real name is asked for
ROSRT_83 = {"windowscodecs.dll": "wincodec.dll", "xaudio2_7.dll": "xaudio27.dll", "xaudio2_8.dll": "xaudio28.dll", "xaudio2_9.dll": "xaudio28.dll", "x3daudio1_7.dll": "x3daud17.dll",
            "xapofx1_5.dll": "xapofx15.dll", "xactengine3_7.dll": "xacten37.dll", "d3dcompiler_47.dll": "d3dcmp47.dll"}
# the same file under a later name: XAudio 2.9 (Windows 10) has the functions and methods of 2.8
ROSRT_ALSO = {"xaudio2_9.dll": "xaudio2_8.dll"}
# one file for many versions, each copied under its own name, which tells the DLL which one it is (src/wine/dxver.h)
ROSRT_FROM = {"d3dx9_%d.dll" % v: "d3dx9_43.dll" for v in range(24, 43)}
ROSRT_FROM.update({"d3dcompiler_%d.dll" % v: "d3dcompiler_47.dll" for v in list(range(33, 44)) + [46]})
ROSRT_83.update({"d3dcompiler_%d.dll" % v: "d3dcmp%d.dll" % v for v in list(range(33, 44)) + [46]})
ROSRT_SET += [(d, "") for d in ROSRT_FROM]
ROSRT_DEMAND += list(ROSRT_FROM)


def rosrt_ini(folder, full, need_over={}):
    """the text of ROSRT.INI for the DLLs that are in folder (full: RetroExtender's own package)"""
    have = {f.lower() for f in os.listdir(folder)}
    if full and os.path.isdir(os.path.join(folder, "..", "gl3")):       # runtime/gl3 beside runtime/rosrt
        have |= {f.lower() for f in os.listdir(os.path.join(folder, "..", "gl3"))}
    have |= {d for d, f in ROSRT_83.items() if f in have}
    have |= {d for d, f in ROSRT_ALSO.items() if f in have}
    have |= {d for d, f in ROSRT_FROM.items() if f in have}
    lines = ["; ReactOS runtime DLLs for systems that lack them (LGPL / GPL, ReactOS 0.4.15,",
             "; https://reactos.org - sources at https://github.com/reactos/reactos).",
             "; REXSETUP copies a DLL next to the program when the host has no such DLL,",
             "; or (value given) one without that export.  by the Retro Driver Consortium (initial development: ages2001)", "[copy]"]
    use = [(d, n) for d, n in ROSRT_SET if d in have and (full or d not in ROSRT_DEMAND)]
    lines += ["%s=%s" % (d.upper(), need_over.get(d, n)) for d, n in use]
    lines += ["[demand]"] + ["%s=1" % d.upper() for d in ROSRT_DEMAND if full and d in have]
    lines += ["[file]"] + ["%s=%s" % (d.upper(), f.upper()) for d, f in ROSRT_83.items() if full and d in have]
    lines += ["[from]"] + ["%s=%s" % (d.upper(), ROSRT_83.get(f, f).upper()) for d, f in ROSRT_FROM.items() if full and d in have]
    lines += ["[register]"] + ["%s=%s" % (d.upper(), k) for d, k in ROSRT_REGISTER.items() if full and d in have]
    lines += ["[com]"] + ["%s=%s" % (d.upper(), c) for d, c in ROSRT_COM if full and d in have]
    lines += ["[typelib]"] + ["%s=%s" % (d.upper(), c) for d, c in ROSRT_TYPELIB if full and d in have]
    return "\r\n".join(lines) + "\r\n"


DEFAULT_REX = ["REXSETUP.exe", "REXUNINS.exe", "REXCFG.exe",
               "REXSHIM.dll", "REXUNI.dll", "REXCORE.dll", "REXDX.dll"]


def machine(exe):
    """x64 or x86, from the program's PE header"""
    with open(exe, "rb") as fh:
        img = fh.read(4096)
    pe = int.from_bytes(img[0x3C:0x40], "little")
    return "x64" if img[pe + 4:pe + 6] == b"\x64\x86" else "x86"


def main(argv):
    if argv[:1] == ["--rosrt-ini"]:              # --rosrt-ini FOLDER [OUT.INI]: for a hand-made installation (tests)
        t = rosrt_ini(argv[1], True)
        if len(argv) > 2:
            with open(argv[2], "w", newline="") as fh:
                fh.write(t)
        else:
            sys.stdout.write(t)
        return 0
    rex = []
    args = []
    winsimd = None
    rxa = False
    sysdrv = False
    rosrt = None
    need_over = {}
    fatwin = None
    fonts = None
    dwrite = None
    net = None
    ucrt = None
    vcrt = None
    it = iter(argv)
    for a in it:
        if a == "--rex":
            rex.append(next(it))
        elif a == "--sys":               # the program loads a kernel driver of its own
            sysdrv = True
        elif a == "--rxa":
            rxa = True
        elif a == "--rosrt":
            rosrt = next(it)
        elif a == "--fatwin":
            fatwin = next(it)
        elif a == "--fonts":
            fonts = next(it)
        elif a == "--dwrite":
            dwrite = next(it)
        elif a == "--net":
            net = next(it)
        elif a == "--ucrt":
            ucrt = next(it)
        elif a == "--vcrt":
            vcrt = next(it)
        elif a == "--rosrt-need":        # this program needs EXPORT from DLL
            d, _, e = next(it).partition("=")
            need_over[d.lower()] = e
        elif a == "--winsimd":
            winsimd = next(it)
        else:
            args.append(a)
    if len(args) != 5:
        print(__doc__)
        return 2
    recipe, payload, out, iconexe, base = args
    shutil.rmtree(out, ignore_errors=True)
    shutil.copytree(payload, out)
    for f in os.listdir(recipe):
        if f.lower() == "src":           # recipe sources (e.g. JINFO.java) stay out
            continue
        src = os.path.join(recipe, f)
        dst = os.path.join(out, f)
        if os.path.isdir(src):
            shutil.copytree(src, dst, dirs_exist_ok=True)
        else:
            shutil.copy(src, dst)
    if winsimd:
        ws = os.path.join(out, "winsimd")
        os.makedirs(ws, exist_ok=True)
        for sub, f in (("i386", "WINSIMD.EXE"), ("i386", "WINSIMD.SYS"),
                       ("i386", "WINSINFO.EXE"), ("9x", "WINSIMD.VXD")):
            shutil.copy(os.path.join(winsimd, "BIN", sub, f), ws)
        for f in ("LICENSE", "README.md"):
            if os.path.exists(os.path.join(winsimd, f)):
                shutil.copy(os.path.join(winsimd, f), os.path.join(ws, f.upper()))
    if fonts:
        fo = os.path.join(out, "REXFONTS")
        os.makedirs(fo, exist_ok=True)
        for f in sorted(os.listdir(fonts)):
            if f.lower().endswith((".ttf", ".txt")):
                shutil.copy(os.path.join(fonts, f), os.path.join(fo, f.upper()))
    if net:
        sub = machine(os.path.join(out, iconexe))
        if os.path.exists(os.path.join(net, sub, "REXNET.DLL")):
            shutil.copy(os.path.join(net, sub, "REXNET.DLL"), os.path.join(out, "REXNET.DLL"))
            dd = os.path.join(out, "REXNET")
            os.makedirs(dd, exist_ok=True)
            for f, name in (("SOURCES.TXT", "SOURCES.TXT"), ("WINELGPL.TXT", "LGPL.TXT"),
                            ("WINEAUTH.TXT", "AUTHORS.TXT"), ("MBEDTLS.TXT", "MBEDTLS.TXT")):
                shutil.copy(os.path.join(net, f), os.path.join(dd, name))
        else:
            print("note: no %s REXNET.DLL in %s" % (sub, net))
    if dwrite:
        sub = machine(os.path.join(out, iconexe))
        shutil.copy(os.path.join(dwrite, sub, "REXDW.DLL"), os.path.join(out, "REXDW.DLL"))
        dd = os.path.join(out, "REXDW")
        os.makedirs(dd, exist_ok=True)
        for f, name in (("SOURCES.TXT", "SOURCES.TXT"), ("WINE-LGPL.TXT", "LGPL.TXT"),
                        ("WINE-AUTHORS.TXT", "AUTHORS.TXT"), ("FREETYPE-FTL.TXT", "FTL.TXT")):
            shutil.copy(os.path.join(dwrite, f), os.path.join(dd, name))
    if ucrt:
        # next to the program, and in every folder with its own VC++ 2015+
        # runtime (helpers such as an updater in a tools\ folder)
        dirs = {os.path.dirname(os.path.join(out, iconexe))}
        for dp, _, fs in os.walk(out):
            if any(f.lower().startswith("vcruntime140") for f in fs):
                dirs.add(dp)
        for exedir in sorted(dirs):
            have = {f.lower() for f in os.listdir(exedir)}
            for f in sorted(os.listdir(ucrt)):
                fl = f.lower()
                if not fl.endswith(".dll") or fl in have:
                    continue
                if fl == "ucrtbase.dll" or fl.startswith("api-ms-win-crt-") or fl.startswith("api-ms-win-core-"):
                    shutil.copy(os.path.join(ucrt, f), os.path.join(exedir, f))
        for f in ("LICENSE.TXT", "SOURCES.TXT"):
            if os.path.exists(os.path.join(ucrt, f)):
                os.makedirs(os.path.join(out, "UCRT"), exist_ok=True)
                shutil.copy(os.path.join(ucrt, f), os.path.join(out, "UCRT", f))
    if vcrt:
        vd = os.path.join(out, "VCRT")
        os.makedirs(vd, exist_ok=True)
        for f in os.listdir(vcrt):
            shutil.copy(os.path.join(vcrt, f), os.path.join(vd, f.upper()))
    if fatwin:
        fb = next((d for d in (os.path.join(fatwin, "bin", "NT"), os.path.join(fatwin, "bin"), fatwin)
                   if os.path.exists(os.path.join(d, "fatwin.sys"))), None)
        if fb is None:
            sys.exit("no fatwin.sys in %s" % fatwin)
        fd = os.path.join(out, "FATWIN")
        os.makedirs(fd, exist_ok=True)
        for f in ("fatwin.sys", "fatinst.exe", "fatchk.exe", "fatfmt.exe"):
            shutil.copy(os.path.join(fb, f), os.path.join(fd, f.upper()))
        for f, t in (("LICENSE", "LICENSE.TXT"), ("README.md", "README.TXT"), ("SOURCES.TXT", "SOURCES.TXT")):
            if os.path.exists(os.path.join(fatwin, f)):      # (Notepad's line ends)
                with open(os.path.join(fatwin, f), "rb") as fh:
                    d = fh.read().replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
                with open(os.path.join(fd, t), "wb") as fh:
                    fh.write(d)
    if rosrt:
        rd = os.path.join(out, "ROSRT")
        os.makedirs(rd, exist_ok=True)
        for dll, need in ROSRT_SET:
            src = os.path.join(rosrt, dll)
            if not os.path.exists(src):
                src = os.path.join(rosrt, "..", "gl3", dll)
            # (the demand ones only with RetroExtender itself: REXSETUP copies
            # what a package brings, and packages run on REXSHIM's COM)
            if dll in ROSRT_DEMAND and base.upper() != "REX":
                continue
            if os.path.exists(src):
                shutil.copy(src, os.path.join(rd, ROSRT_83.get(dll, dll).upper()))
        for dll in ROSRT_OWN:
            if base.upper() == "REX" and os.path.exists(os.path.join(rosrt, dll)):
                shutil.copy(os.path.join(rosrt, dll), os.path.join(rd, dll.upper()))
        # OPENGL32.DLL is Mesa (MIT), built by tools/mkgl.sh
        if os.path.exists(os.path.join(rd, "OPENGL32.DLL")):
            for f, name in (("MESA.TXT", "MESA.TXT"), ("SOURCES.TXT", "GLSRC.TXT")):
                g = os.path.join(rosrt, "..", "opengl", f)
                if os.path.exists(g):
                    shutil.copy(g, os.path.join(rd, name))
        # REXGL3.DLL and REXGAL3.DLL are a newer Mesa (MIT), fetched by tools/mkgl3.sh
        if os.path.exists(os.path.join(rd, "REXGL3.DLL")):
            for f, name in (("LICENCES.TXT", "GL3LIC.TXT"), ("SOURCES.TXT", "GL3SRC.TXT")):
                shutil.copy(os.path.join(rosrt, "..", "gl3", f), os.path.join(rd, name))
        # Windows Installer: REXLDR runs MSI\MSIEXEC.EXE for .msi packages and
        # REXCORE for "msiexec" on systems without one.  A folder of its own:
        # the DLLs it needs are put beside it, ROSRT's stay as shipped
        if os.path.exists(os.path.join(rosrt, "msiexec.exe")) and os.path.exists(os.path.join(rd, "MSI.DLL")):
            md = os.path.join(out, "MSI")
            os.makedirs(md, exist_ok=True)
            shutil.copy(os.path.join(rosrt, "msiexec.exe"), os.path.join(md, "MSIEXEC.EXE"))
        # the command interpreter for systems whose CMD.EXE knows no script of today, and what scripts call
        # (REXCORE starts CMD\RXCMD.EXE there, shell_line; tools/mkwine.sh prog_cmd ...)
        cm = os.path.join(rosrt, "..", "cmd")
        if base.upper() == "REX":
            if not os.path.exists(os.path.join(cm, "x86", "rxcmd.exe")):
                sys.exit("mkpkg: runtime/cmd/x86/rxcmd.exe is missing")
            md = os.path.join(out, "CMD")
            os.makedirs(md, exist_ok=True)
            for f in os.listdir(os.path.join(cm, "x86")):
                shutil.copy(os.path.join(cm, "x86", f), os.path.join(md, f.upper()))
            shutil.copy(os.path.join(cm, "SOURCES.TXT"), os.path.join(md, "SOURCES.TXT"))
        for dll, cls in ROSRT_COM:                        # (COM servers only: MSXML 3)
            if base.upper() == "REX" and os.path.exists(os.path.join(rosrt, dll)):
                shutil.copy(os.path.join(rosrt, dll), os.path.join(rd, ROSRT_83.get(dll, dll).upper()))
        for dll, cls in ROSRT_TYPELIB:                    # (their lines in ROSRT.INI come from the files that are there)
            if base.upper() == "REX" and os.path.exists(os.path.join(rosrt, dll)):
                shutil.copy(os.path.join(rosrt, dll), os.path.join(rd, dll.upper()))
        if base.upper() == "REX":                         # nothing of runtime/rosrt may be left out without a word
            lost = [f for f in os.listdir(rosrt) if f.lower().endswith((".dll", ".tlb", ".ocx")) and f.lower() != "msiexec.exe"
                    and not os.path.exists(os.path.join(rd, ROSRT_83.get(f.lower(), f).upper()))]
            if lost:
                sys.exit("mkpkg: in runtime/rosrt but in no list of this script: " + " ".join(sorted(lost)))
        with open(os.path.join(rd, "ROSRT.INI"), "w", newline="") as fh:
            fh.write(rosrt_ini(rd, base.upper() == "REX", need_over))
    for f in (rex or DEFAULT_REX) + (["REXLDR.exe", "REXK.SYS"] if sysdrv else []):
        shutil.copy(os.path.join(ROOT, "bin", "x86", f), os.path.join(out, f.upper()))
    subprocess.run([sys.executable, os.path.join(HERE, "mkappico.py"),
                    os.path.join(out, iconexe), out, base], check=True)
    for f in os.listdir(out):
        if f.startswith("_") and f.endswith(".png"):
            os.remove(os.path.join(out, f))
    if rxa:
        keep = {"REXSETUP.EXE", "REXPKG.INI", "PACKS.INI", "ROSRT", "FATWIN", "VCRT"}
        stage = out + ".rxa-stage"
        shutil.rmtree(stage, ignore_errors=True)
        os.makedirs(stage)
        for f in os.listdir(out):
            if f.upper() in keep or f.upper().endswith(".ICO"):
                continue
            shutil.move(os.path.join(out, f), os.path.join(stage, f))
        subprocess.run([sys.executable, os.path.join(HERE, "mkrxa.py"), stage,
                        os.path.join(out, "PAYLOAD.RXA")], check=True)
        shutil.rmtree(stage)
    n = sum(len(fs) for _, _, fs in os.walk(out))
    print("package %s: %d files" % (out, n))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
