#!/usr/bin/env bash
# mksetup.sh - build RetroExtender's own setup package (the SETUP folder of a release)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mksetup.sh [OUT_DIR]            default: ./SETUP
#
# SETUP\REXSETUP.EXE installs RetroExtender itself: the launcher (REXLDR.EXE,
# and REXLDR.COM for command prompts)
# with the runtime beside it (REXSHIM, REXCORE, REXUNI, REXDX, REXCFG, REXPATCH),
# the Windows Runtime for packaged programs (REXWRT), DirectWrite (REXDW.DLL), the network DLL (REXNET.DLL) and the fonts
# (REXFONTS\) for programs that need them, the ReactOS runtime DLLs (ROSRT\),
# the Visual C++ runtimes (VCRT\, tools/mkvcrt.py), the descriptions of known
# programs (APPS\, tools/mkapps.py), WINSIMD for the systems that need it,
# FATWIN (long file names on FAT drives of Windows NT 3.1), the manual and the licence.  Every name is 8.3, so the folder can be copied to any
# medium.  Needs the built binaries in bin/x86 and the runtime/ folders
# (tools/fetchpacks.sh, tools/mkdwrite.sh, tools/mknet.sh).  REX64\ runs x64
# programs on 32-bit Windows.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$HERE/SETUP}"
PAY="$(mktemp -d)"
trap 'rm -rf "$PAY"' EXIT
cp "$HERE/bin/x86/REXLDR.exe"   "$PAY/REXLDR.EXE"
cp "$HERE/bin/x86/REXLDR.com"   "$PAY/REXLDR.COM"
cp "$HERE/bin/x86/REXPATCH.exe" "$PAY/REXPATCH.EXE"
cp "$HERE/bin/x86/REXK.SYS"     "$PAY/REXK.SYS"
cp "$HERE/bin/x86/REXRUND.exe"  "$PAY/REXRUND.EXE"
cp "$HERE/bin/x86/REXNONE.exe"  "$PAY/REXNONE.EXE"
cp "$HERE/bin/x86/REXWRT.dll"   "$PAY/REXWRT.DLL"
mkdir "$PAY/HH"; cp "$HERE/bin/x86/HH.exe" "$PAY/HH/HH.EXE"      # (compiled HTML help files)
mkdir "$PAY/CLR"; cp "$HERE/runtime/clr/x86/MSCOREE.DLL" "$PAY/CLR/"      # (for .NET 5 and later before Windows XP: src/clr/cordoor.c)
mkdir -p "$PAY/ORIG"; cp "$HERE/packages/REX/ORIG.TXT" "$PAY/ORIG/READ.ME"
python3 "$HERE/tools/mkapps.py" "$PAY/APPS" "$HERE/packages"
# the manual and the licence as text files with DOS line ends (Notepad of every Windows shows them; no Markdown marks, no pictures)
python3 "$HERE/tools/md2txt.py" "$HERE/MANUAL.md" "$PAY/MANUAL.TXT"
sed 's/\r$//; s/$/\r/' "$HERE/LICENSE"   > "$PAY/LICENSE.TXT"
# the engine for HTML pages (tools/mkgecko.sh)
[ ! -s "$HERE/runtime/gecko/XUL.DLL" ] || { mkdir "$PAY/GECKO"; cp "$HERE"/runtime/gecko/* "$PAY/GECKO/"; }
# x64 programs on 32-bit Windows NT (docs/REX64.md; build/build.sh rex64)
mkdir -p "$PAY/REX64/SYSTEM64"
cp "$HERE/bin/x86/REX64.EXE" "$HERE/bin/x86/REX64W.EXE" "$HERE/bin/x86/REX64.SYS" "$PAY/REX64/"
[ ! -f "$HERE/bin/x86/REX64.VXD" ] || cp "$HERE/bin/x86/REX64.VXD" "$PAY/REX64/"      # (Windows 9x; used only with REX64_VXD=1 so far)
cp "$HERE"/bin/x86/SYSTEM64/*.DLL "$HERE"/bin/x86/SYSTEM64/*.OCX "$HERE"/bin/x86/SYSTEM64/REX64DRV.EXE "$PAY/REX64/SYSTEM64/"   # (the EXE: the host of x64 drivers)
[ ! -f "$HERE/runtime/gl64/GLSRC.TXT" ] || cp "$HERE/runtime/gl64/GLSRC.TXT" "$PAY/REX64/"
cp "$HERE"/runtime/rex64/*.TXT "$PAY/REX64/"
python3 "$HERE/tools/mkpkg.py" "$HERE/packages/REX" "$PAY" "$OUT" REXLDR.EXE REX \
    --rosrt "$HERE/runtime/rosrt" --winsimd "$HERE/runtime/winsimd" --fatwin "$HERE/runtime/fatwin" \
    --fonts "$HERE/runtime/fonts" --dwrite "$HERE/runtime/dwrite" --net "$HERE/runtime/net" \
    $( [ -s "$HERE/runtime/vcrt/VCRT.INI" ] && echo --vcrt "$HERE/runtime/vcrt" )
# every name must be 8.3
bad="$(cd "$OUT" && find . | awk -F/ '{ n=$NF; if (n==".") next; split(n,a,"."); if (length(a[1])>8 || length(a[2])>3 || n ~ /\..*\./) print }')"
[ -z "$bad" ] || { echo "names that are not 8.3:"; echo "$bad"; exit 1; }
echo "$OUT  ($(du -sh "$OUT" | cut -f1))"
