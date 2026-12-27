#!/usr/bin/env bash
# mkdwrite.sh - build REXDW.DLL, RetroExtender's DirectWrite for Windows
# versions that have none (everything before Windows 7)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkdwrite.sh [OUT_DIR]          (default: runtime/dwrite)
#
# REXDW.DLL is Wine's dwrite (LGPL 2.1 or later) with FreeType (FreeType
# License) linked into the same file:
#
#   Wine's dlls/dwrite/*.c            unchanged, except src/dwrite/wine-dwrite.patch
#                                     (where the list of system fonts comes from)
#   src/dwrite/compat/                the handful of Wine-only headers, as plain C
#   src/dwrite/rexdw.c, rexdwsys.c    FreeType look-up table; system font list for
#                                     NT 3.x / 9x; the font file behind a DC
#   src/dwrite/rexdwcrt.c, rexdwft.c  the C library functions used and FreeType's
#                                     memory interface: REXDW.DLL imports only
#                                     KERNEL32, GDI32, USER32 and ADVAPI32
#   FreeType                          default modules, linked in
#
# Needs: mingw-w64 (i686 and x86_64 gcc, widl), curl, tar, patch.
# The sources are downloaded once into $REX_DW_SRC (default build/dwsrc):
#   WINE_VERSION (default 11.0)      https://dl.winehq.org/wine/source/
#   FREETYPE_VERSION (default 2.14.3) https://download.savannah.gnu.org/releases/freetype/
# or point WINE_SRC / FREETYPE_SRC at unpacked trees.
#
# Result: OUT_DIR/x86/REXDW.DLL, OUT_DIR/x64/REXDW.DLL, the licence texts and
# SOURCES.TXT (what exactly was built).  tools/mkpkg.py --dwrite OUT_DIR puts
# it into a package.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$HERE/runtime/dwrite}"
SRC="${REX_DW_SRC:-$HERE/build/dwsrc}"
WV="${WINE_VERSION:-11.0}"
FV="${FREETYPE_VERSION:-2.14.3}"
G="$HERE/src/dwrite"
mkdir -p "$SRC" "$OUT"

if [ -z "${WINE_SRC:-}" ]; then
    WINE_SRC="$SRC/wine-$WV"
    if [ ! -d "$WINE_SRC/dlls/dwrite" ]; then
        echo "[*] Wine $WV source"
        [ -s "$SRC/wine-$WV.tar.xz" ] || curl -fsSL -m 900 -o "$SRC/wine-$WV.tar.xz" "https://dl.winehq.org/wine/source/${WV%.*}.0/wine-$WV.tar.xz" ||
            curl -fsSL -m 900 -o "$SRC/wine-$WV.tar.xz" "https://dl.winehq.org/wine/source/${WV%.*}.x/wine-$WV.tar.xz"
        tar -C "$SRC" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/dlls/dwrite" "wine-$WV/include" "wine-$WV/COPYING.LIB" "wine-$WV/LICENSE" "wine-$WV/AUTHORS"
    fi
fi
if [ -z "${FREETYPE_SRC:-}" ]; then
    FREETYPE_SRC="$SRC/freetype-$FV"
    if [ ! -d "$FREETYPE_SRC/src" ]; then
        echo "[*] FreeType $FV source"
        [ -s "$SRC/freetype-$FV.tar.xz" ] || curl -fsSL -m 600 -o "$SRC/freetype-$FV.tar.xz" "https://download.savannah.gnu.org/releases/freetype/freetype-$FV.tar.xz"
        tar -C "$SRC" -xJf "$SRC/freetype-$FV.tar.xz"
    fi
fi

B="$SRC/build"
rm -rf "$B"; mkdir -p "$B/gen/wine" "$B/wsrc"
# the dwrite sources, patched
cp -r "$WINE_SRC/dlls/dwrite/." "$B/wsrc/"
rm -rf "$B/wsrc/tests"
# the patch: the system font list comes from src/dwrite/rexdwsys.c, and the lines
# that label critical sections for Wine's debugger are dropped (they write to a
# field other headers do not have; Windows 95 has no such structure at all)
(cd "$B/wsrc" && patch -s -p1 < "$G/wine-dwrite.patch")
cp "$WINE_SRC/include/wine/list.h" "$WINE_SRC/include/wine/rbtree.h" "$B/gen/wine/"

FTS="base/ftinit base/ftdebug base/ftbase base/ftbbox base/ftglyph base/ftbitmap base/ftmm
     base/ftsynth base/fttype1 base/ftwinfnt base/ftbdf base/ftcid base/ftfstype base/ftgasp base/ftpfr
     base/ftstroke truetype/truetype type1/type1 cff/cff cid/type1cid pfr/pfr type42/type42 winfonts/winfnt
     pcf/pcf bdf/bdf sfnt/sfnt autofit/autofit pshinter/pshinter smooth/smooth raster/raster psaux/psaux
     psnames/psnames gzip/ftgzip lzw/ftlzw sdf/sdf svg/svg"
DWS="main font gdiinterop freetype analyzer bidi bracket direction format layout linebreak mirror opentype
     scripts shape shapers/arabic shapers/arabic_table"

build() {   # <triplet> <subdir> <cpu flags> <entry symbol>
    local T="$1" D="$2" CPU="$3 -D_CRTIMP= -fno-asynchronous-unwind-tables" ENTRY="$4" O="$B/$2"
    mkdir -p "$O" "$OUT/$D"
    echo "[*] $D: headers from Wine's IDL"
    for i in dwrite dwrite_1 dwrite_2 dwrite_3; do
        "$T-widl" -h -I "$WINE_SRC/include" -o "$B/gen/$i.h" "$WINE_SRC/include/$i.idl"
    done
    echo "[*] $D: FreeType"
    for f in $FTS; do
        "$T-gcc" -c -O2 $CPU -w -DFT2_BUILD_LIBRARY -include "$G/compat/rexdw_ftpre.h" -I"$FREETYPE_SRC/include" \
            -o "$O/ft_$(basename "$f").o" "$FREETYPE_SRC/src/$f.c"
    done
    "$T-gcc" -c -O2 $CPU -Wall -DFT2_BUILD_LIBRARY -I"$FREETYPE_SRC/include" -o "$O/ft_rexdwft.o" "$G/rexdwft.c"
    echo "[*] $D: dwrite"
    for f in $DWS; do
        "$T-gcc" -c -O2 $CPU -w -D_WIN32_WINNT=0x0A00 -DWINE_NO_LONG_TYPES -D__WINESRC__ -DCOBJMACROS -DWIDL_C_INLINE_WRAPPERS \
            -include "$G/compat/rexdw_pre.h" -I"$G/compat" -I"$B/gen" -I"$FREETYPE_SRC/include" -I"$B/wsrc" \
            -o "$O/dw_$(basename "$f").o" "$B/wsrc/$f.c"
    done
    "$T-gcc" -c -O2 $CPU -Wall -I"$FREETYPE_SRC/include" -I"$G" -o "$O/rexdw.o" "$G/rexdw.c"
    "$T-gcc" -c -O2 $CPU -Wall -o "$O/rexdwsys.o" "$G/rexdwsys.c"
    "$T-gcc" -c -O2 $CPU -Wall -fno-builtin -fno-tree-loop-distribute-patterns -o "$O/rexdwcrt.o" "$G/rexdwcrt.c"
    "$T-gcc" -shared -nostdlib -o "$OUT/$D/REXDW.DLL" "$O"/dw_*.o "$O/rexdw.o" "$O/rexdwsys.o" "$O/rexdwcrt.o" "$O"/ft_*.o \
        "$G/rexdw.def" -lgdi32 -luser32 -ladvapi32 -lkernel32 -luuid -lgcc \
        -Wl,-e,"$ENTRY" -Wl,--enable-stdcall-fixup -Wl,-Map,"$OUT/$D/REXDW.MAP" -s
    ls -l "$OUT/$D/REXDW.DLL"
}
# 32-bit: plain Pentium code (no CMOV/SSE), so the DLL is no reason for a CPU limit
build i686-w64-mingw32   x86 "-march=i586 -mtune=generic" "_DllMainCRTStartup@12"
build x86_64-w64-mingw32 x64 "" "DllMainCRTStartup"

cp "$WINE_SRC/COPYING.LIB" "$OUT/WINE-LGPL.TXT"
cp "$WINE_SRC/AUTHORS"     "$OUT/WINE-AUTHORS.TXT"
cp "$FREETYPE_SRC/docs/FTL.TXT" "$OUT/FREETYPE-FTL.TXT"
cat > "$OUT/SOURCES.TXT" <<EOF
REXDW.DLL - DirectWrite for Windows versions before Windows 7 (RetroExtender, by the Retro Driver Consortium (initial development: ages2001))

Built by tools/mkdwrite.sh from:

  Wine $WV, dlls/dwrite          https://dl.winehq.org/wine/source/
      GNU Lesser General Public License 2.1 or later (WINE-LGPL.TXT)
      changed by src/dwrite/wine-dwrite.patch of the RetroExtender sources
  FreeType $FV                    https://download.savannah.gnu.org/releases/freetype/
      FreeType License (FREETYPE-FTL.TXT).  Portions of this software are
      copyright (C) The FreeType Project (www.freetype.org).  All rights reserved.
  src/dwrite/ of the RetroExtender sources (glue; same licence as RetroExtender)

REXDW.DLL as a whole is distributed under the LGPL 2.1 or later.  You may
replace it with your own build: tools/mkdwrite.sh rebuilds it from the
sources named above.
EOF
echo "[*] done: $OUT"
