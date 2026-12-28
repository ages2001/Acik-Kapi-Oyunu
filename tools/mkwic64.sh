#!/usr/bin/env bash
# mkwic64.sh - REX64: WINDOWSCODECS.DLL for x64 programs (pictures: PNG, JPEG, TIFF, GIF, BMP, ICO, DDS), from Wine's sources
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkwic64.sh                     -> runtime/rex64/WINCODEC.DLL     (src/rex64/build64.sh first)
#
# x64 programs create COM objects in their own process: the 64-bit OLE32.DLL
# of REX64 (src/rex64/dll/ole32.c) loads the DLL that has the class.  This
# one is Wine 11.0's (LGPL 2.1 or later), with the same patch and additions
# the 32-bit one has (src/wine/, tools/mkwine.sh) and src/rex64/wic/.
#
# Needs: mingw-w64 (x86_64 gcc, widl, windres), python3.  Sources in
# $REX_WINE64_SRC (default build/wine64src): wine-11.0, unpacked, of https://dl.winehq.org/wine/source/
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${REX_WINE64_SRC:-$HERE/build/wine64src}"
OUT="${1:-$HERE/runtime/rex64}"; LIB64="$HERE/build/obj/rex64"
W="$SRC/wine-${WINE_VERSION:-11.0}"
T=x86_64-w64-mingw32
G="$HERE/src/wine"
B="$SRC/build"; GEN="$B/gen"; LIBD="$B/lib"; mkdir -p "$GEN" "$LIBD" "$OUT"
[ -d "$W/dlls" ] || { echo "no Wine source at $W"; exit 1; }
if [ ! -f "$GEN/.done" ]; then
    for f in "$W"/include/*.idl; do
        b="$(basename "$f" .idl)"; case "$b" in windows.*) continue;; esac
        "$T-widl" -h -I "$W/include" -I "$GEN" -o "$GEN/$b.h" "$f" 2>/dev/null || true
    done
    for f in "$GEN"/.x*; do [ ! -f "$f" ] || unlink "$f"; done
    # (last error, thread and process number from KERNEL32: tools/mkwine.sh says why)
    sed 's/^#elif defined(__WINESRC__)$/#elif 0/' "$W/include/winbase.h" > "$GEN/winbase.h"; touch "$GEN/.done"
fi
DEFS="-D__WINESRC__ -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD -DREX_WINEDLL -DREX_NOTEB"
WINC="-I$HERE/src/net/compat -I$GEN -I$W/include -I$W/include/msvcrt"
CPU="-mcmodel=small -O2 -ffunction-sections -fno-strict-aliasing -fmacro-prefix-map=$SRC/="
FL="$CPU $DEFS -Werror=implicit-function-declaration -Werror=int-conversion"
compile() { "$T-gcc" -c "$@" 2> "$B/warnings.txt" || { grep -m3 -A6 error "$B/warnings.txt"; return 1; }; }
PINC="-DFAR= -DZ_SOLO -I$W/libs/tiff/libtiff -I$W/libs/jpeg -I$W/libs/png -I$W/libs/zlib"
plib() {                                                         # the picture libraries
    local n s d o; for n in "$@"; do
        d="$B/p_$n"; mkdir -p "$d"; [ ! -s "$LIBD/libw$n.a" ] || continue
        for s in $(sed -n '/^SOURCES/,$p' "$W/libs/$n/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.c\b'); do o="$d/$(basename "${s%.c}").o"; [ -f "$o" ] || compile $CPU -w -D_ACRTIMP= -D_CRTIMP= -D_MSVCR_VER=0 -D__WINE_PE_BUILD $PINC $WINC -o "$o" "$W/libs/$n/$s"; done
        "$T-ar" rc "$LIBD/libw$n.a" "$d"/*.o
    done
}
for l in SHLWAPI MSVCRT; do                                       # (kept in the repository: import libraries from their own lists)
    python3 -I -c "import pefile, sys; p = pefile.PE(sys.argv[1], fast_load=True); p.parse_data_directories([0]); print('LIBRARY %s\nEXPORTS' % sys.argv[2]); [print(' ' + e.name.decode()) for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name and not e.name.startswith(b'?')]" "$HERE/runtime/rex64/$l.DLL" $l.DLL > "$B/$l.def"
    "$T-dlltool" -d "$B/$l.def" -l "$LIBD/lib$l.a"
done
for M in windowscodecs; do
    P="$B/$M"; O="$B/$M.obj"; OBJS=""; PROXY=""; echo "[*] $M"
    if [ ! -f "$P/.done" ] || { [ -f "$G/$M.patch" ] && [ "$G/$M.patch" -nt "$P/.done" ]; }; then
        [ ! -d "$P" ] || find "$P" -type f -delete; mkdir -p "$P"; cp -r "$W/dlls/$M/." "$P/"
        sed -i '/DebugInfo->Spare\[0\] *=/d' "$P"/*.c
        for s in "$P"/*.rc; do [ ! -f "$s" ] || sed -i 's/"#msgctxt#[^#"]*#/"/' "$s"; done
        [ ! -f "$G/$M.patch" ] || (cd "$P" && patch -s -p1 < "$G/$M.patch"); sed -i 's/HKEY_CLASSES_ROOT/rex_classes()/; 0,/^#include "wincodecs_private.h"/s//#include "wincodecs_private.h"\n#include "wicreg.h"/' "$P/info.c" "$P/regsvr.c"; touch "$P/.done"
    fi
    mkdir -p "$O"; LIBS="$(sed -n 's/^IMPORTS *= *//p' "$P/Makefile.in" | tr ' ' '\n' | grep -v '^$\|\$' | grep -v "^uuid$\|^ucrtbase\|^msvcrt\|^ntdll$\|^kernelbase$\|^$M$" | sed 's/^/-l/' | tr '\n' ' ')"; CF="$FL"
    case "$M" in windowscodecs) plib tiff jpeg png zlib; CF="$FL $PINC"; LIBS="-lwtiff -lwjpeg -lwpng -lwzlib $(echo "$LIBS" | tr a-z A-Z | sed 's/-L/-l/g')";; esac
    SRCS="$(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.\(c\|rc\|idl\)\b')"
    WL="$T-widl --win64 --nostdinc -I $P -I $GEN -I $W/include"
    for s in $SRCS; do case "$s" in *.idl) $WL -h -o "$P/$(basename "$s" .idl).h" "$P/$s";; esac; done
    for s in $SRCS; do
        [ "$M/$s" = windowscodecs/uuid.c ] || ! grep -q "pragma makedep implib" "$P/$s" || continue
        o="$O/$(basename "${s%.*}")"
        case "$s" in
        *.c)  o="$o.o"; [ -f "$o" ] && [ "$o" -nt "$P/$s" ] || compile $CF -w -DWDLL="\"$M\"" -I"$P" -I"$G" -I"$HERE/src/rex64/wic" $WINC -o "$o" "$P/$s";;
        *.rc) o="$o.res.o"; (cd "$P" && "$T-windres" --preprocessor-arg=-w -I . -I "$G" -I "$GEN" -I "$W/include" -O coff -o "$o" "$s");;
        *.idl) o="";;                                            # (no proxies: objects stay in their process; no registration: OLE32 knows them)
        esac; OBJS="$OBJS $o"
    done
    for s in "$G/${M}"_*.c; do [ -f "$s" ] || continue; o="$O/x$(basename "${s%.c}").o"; OBJS="$OBJS $o"; compile $CF -w $WINC -I"$P" -o "$o" "$s"; done
    compile $FL -w -D_PROPSYS_ $WINC -o "$O/propvar.o" "$W/dlls/propsys/propvar.c"; OBJS="$OBJS $O/propvar.o"       # (what PROPSYS.DLL of SYSTEM64 has not)
    compile $CF -w $WINC -I"$HERE/src/rex64/wic" -o "$O/wicreg.o" "$HERE/src/rex64/wic/wicreg.c"; OBJS="$OBJS $O/wicreg.o"
    compile $FL -w -DWDLL="\"$M\"" $WINC -o "$O/wdbg.o" "$G/wdbg.c"
    for s in exception setjmp dll_canunload dll_main; do compile $FL -w $WINC -o "$O/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    compile $CPU -w $DEFS $WINC -o "$O/we_uuid.o" "$W/libs/uuid/uuid.c"; "$T-ar" rc "$O/libwx.a" "$O"/we_*.o
    "$T-nm" $OBJS "$O"/we_*.o 2>/dev/null | awk '$2 == "T" { print $3 }' | sort -u > "$O/have.txt"
    python3 -I - "$P/$M.spec" "$O/have.txt" WINCODEC.DLL > "$O/$M.def" <<'PY'
import re, sys
have = set(open(sys.argv[2]).read().split()); print("LIBRARY", sys.argv[3]); print("EXPORTS")
for l in open(sys.argv[1]):
    m = re.match(r'\s*(\S+)\s+(stdcall|cdecl)\s+((?:-\S+\s+)*)([^\s(]+)\s*\([^)]*\)\s*(\S*)', l)
    if not m: continue
    n, f = m[4], m[5] or m[4]; priv = " PRIVATE" if "-private" in m[3] else ""
    if f in have: print(" %s%s%s" % (n, "" if n == f else "=" + f, priv))
    else: print("  (not there: %s)" % n, file=sys.stderr)
PY
    D=WINCODEC.DLL
    "$T-gcc" -shared -nostdlib -o "$OUT/$D" $OBJS "$O/wdbg.o" "$O/$M.def" -L"$LIBD" -L"$LIB64" -Wl,--start-group "$O/libwx.a" $LIBS -Wl,--end-group -lUSER32 -lADVAPI32 -lKERNEL32 -lNTDLL -lMSVCRT -lgcc \
        -Wl,-e,wine_entry -Wl,--exclude-all-symbols -Wl,--gc-sections -Wl,--image-base,0x12200000 -Wl,-Map,"$O/$M.map" -s
    ls -l "$OUT/$D"
done
