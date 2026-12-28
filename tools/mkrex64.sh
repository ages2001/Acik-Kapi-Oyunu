#!/usr/bin/env bash
# mkrex64.sh [OUT] - REX64: the DLLs for x64 programs that come from the sources of Wine 11.0 -> runtime/rex64
# by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
#
# The C runtime (MSVCRT, UCRTBASE, VCRT140), COMCTL32 and SHLWAPI, as 64-bit code on REX64's own KERNEL32, USER32 ...
# Needs the unpacked sources (REX_WINE_SRC, default build/winesrc, see tools/mknet.sh), mingw for both targets and nasm.  The result
# is kept in the repository: build/build.sh rex64 needs no Wine sources and puts these files beside the DLLs it builds.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; OUT="${1:-$HERE/runtime/rex64}"; W="${REX_WINE_SRC:-$HERE/build/winesrc}/wine-11.0"
[ -d "$W/dlls/msvcrt" ] || { echo "no Wine 11.0 sources in $W (REX_WINE_SRC)"; exit 1; }
mkdir -p "$OUT"
bash "$HERE/src/rex64/build64.sh" >/dev/null
bash "$HERE/tools/mkcrt64.sh" "$OUT"
bash "$HERE/tools/mkwine64.sh" "$OUT" comctl32 shlwapi shcore
crlf() { sed 's/\r$//; s/$/\r/' "$1" > "$2"; }
crlf "$W/COPYING.LIB" "$OUT/LGPL.TXT"; crlf "$W/AUTHORS" "$OUT/AUTHORS.TXT"; crlf "$W/libs/musl/COPYRIGHT" "$OUT/MUSL.TXT"
cat > "$OUT/SOURCES.tmp" <<'T'
SYSTEM64\MSVCRT.DLL, UCRTBASE.DLL, VCRT140.DLL, COMCTL32.DLL, SHLWAPI.DLL, SHCORE.DLL - for x64 programs on 32-bit Windows
(RetroExtender, by the Retro Driver Consortium (initial development: ages2001))

Built by tools/mkrex64.sh from:

  Wine 11.0: msvcrt, ucrtbase, comctl32, shlwapi, kernelbase (path.c, string.c), shcore (main.c), winecrt0
      https://dl.winehq.org/wine/source/      GNU Lesser General Public License 2.1 or later (LGPL.TXT, AUTHORS.TXT), unchanged
  musl's mathematics, as Wine 11.0 brings it (libs/musl)      MIT licence (MUSL.TXT)
  src/rex64/crt/ and src/wine/comctl32_v6_late.c of the RetroExtender sources

You may replace them with your own build: tools/mkrex64.sh makes them again from the sources named above.
All other files of REX64\ are RetroExtender's own (GPL 2.0): src/rex64/.
T
crlf "$OUT/SOURCES.tmp" "$OUT/SOURCES.TXT"; rm "$OUT/SOURCES.tmp"
bash "$HERE/src/rex64/build64.sh" >/dev/null      # (they go to bin/x86/SYSTEM64 too)
ls -l "$OUT"
