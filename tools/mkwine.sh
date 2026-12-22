#!/usr/bin/env bash
# mkwine.sh - build runtime DLLs of runtime/rosrt/ from Wine's sources
# by ages2001
#
#   tools/mkwine.sh MODULE...            (gdiplus, msvcrt, riched20)
#   RN_TRACE=1 tools/mkwine.sh MODULE    with Wine's TRACE lines (REX_TRACE and REX_WINETRACE=1)
#
# runtime/rosrt/ has the DLLs a Windows before 2000 / XP lacks, from ReactOS
# 0.4.15 - which took them from Wine some years ago.  A module built here
# comes from Wine 11.0 (LGPL 2.1 or later) and takes the place of the older
# one: a plain DLL for Pentium and later that imports MSVCRT.DLL and the
# system's DLLs.  src/wine/<module>.patch, where there is one, says what is
# changed and why.
#
# Needs: mingw-w64 (gcc, widl, windres), curl, tar, patch, python3.  Sources in
# $REX_WINE_SRC (default build/winesrc): wine-11.0.tar.xz of https://dl.winehq.org/wine/source/
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${REX_WINE_SRC:-$HERE/build/winesrc}"
WV="${WINE_VERSION:-11.0}"
OUT="${OUT:-$HERE/runtime/rosrt}"
T="${T:-i686-w64-mingw32}"
CPU="${CPU--march=i586 -mtune=generic}"
G="$HERE/src/wine"
W="$SRC/wine-$WV"
mkdir -p "$SRC"
NEED=""; for M in "$@"; do [ -d "$W/dlls/$M" ] || NEED=1; done
if [ -n "$NEED" ] || [ ! -d "$W/libs/musl" ]; then
    [ -s "$SRC/wine-$WV.tar.xz" ] || curl -fsSL -m 900 -o "$SRC/wine-$WV.tar.xz" "https://dl.winehq.org/wine/source/${WV%.*}.0/wine-$WV.tar.xz"
    tar -C "$SRC" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/dlls" "wine-$WV/include" "wine-$WV/libs" "wine-$WV/COPYING.LIB" "wine-$WV/AUTHORS"
fi
B="$SRC/build"; GEN="$B/gen"; mkdir -p "$GEN"
# headers from Wine's IDL (fragments and what this widl cannot read are not needed)
if [ ! -f "$GEN/.done" ]; then
    for f in "$W"/include/*.idl; do
        b="$(basename "$f" .idl)"; case "$b" in windows.*) continue;; esac
        "$T-widl" -h -I "$W/include" -I "$GEN" -o "$GEN/$b.h" "$f" 2>/dev/null || true
    done
    for f in "$GEN"/.x*; do [ ! -f "$f" ] || unlink "$f"; done
    touch "$GEN/.done"
fi
# C99 mathematics MSVCRT.DLL does not have (sincos, fmax, erf ...): musl's, as Wine ships it (MIT licence)
MUSL="$B/libmusl.a"
if [ ! -s "$MUSL" ]; then
    mkdir -p "$B/musl"
    for s in "$W"/libs/musl/src/math/*.c; do
        "$T-gcc" -c $CPU -O2 -w -ffunction-sections -fno-builtin -fno-asynchronous-unwind-tables -D_ACRTIMP= -D_CRTIMP= -D_UCRT -I"$W/libs/musl/src/internal" \
            -I"$W/include/msvcrt" -I"$W/include" -o "$B/musl/$(basename "$s" .c).o" "$s" || echo "  (musl: $(basename "$s") left out)"
    done
    "$T-gcc" -c $CPU -O2 -w -D_ACRTIMP= -D_CRTIMP= -D_MSVCR_VER=0 -I"$W/include/msvcrt" -I"$W/include" -o "$B/musl/wmath.o" "$G/wmath.c"
    "$T-ar" rc "$MUSL" "$B"/musl/*.o
fi
# MSVCRT.DLL under the names it exports (the import library of mingw-w64 leaves out pow, exp, fmod ...)
CRT="$B/libcrt.a"
if [ ! -s "$CRT" ]; then
    python3 -I - "$HERE/runtime/rosrt/msvcrt.dll" "$B/crt.def" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read(); pe = struct.unpack_from("<I", d, 0x3C)[0]
n, osz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
sec = [struct.unpack_from("<IIII", d, pe + 24 + osz + 40 * i + 8) for i in range(n)]
off = lambda r: next(r - va + p for vs, va, rs, p in sec if va <= r < va + max(vs, rs))
e = off(struct.unpack_from("<I", d, pe + 24 + 96)[0]); cnt = struct.unpack_from("<I", d, e + 24)[0]; t = off(struct.unpack_from("<I", d, e + 32)[0])
names = [d[(o := off(struct.unpack_from("<I", d, t + 4 * i)[0])):d.index(b"\0", o)].decode() for i in range(cnt)]
DATA = {"_acmdln", "_wcmdln", "_iob", "_environ", "_wenviron", "_fmode", "_commode", "_pctype", "_pwctype", "_sys_nerr", "_HUGE", "_mbctype", "_mbcasemap", "_timezone", "_daylight", "_tzname", "__argc", "__argv", "__wargv", "__mb_cur_max", "_osver", "_winver", "_winmajor", "_winminor", "_pgmptr", "_wpgmptr", "_adjust_fdiv", "_dstbias", "__initenv", "__winitenv", "_fileinfo", "_cpumode"}
open(sys.argv[2], "w").write("LIBRARY msvcrt.dll\nEXPORTS\n" + "\n".join("%s%s" % (x, " DATA" if x in DATA else "") for x in names if not x.startswith("?") and x not in ("snprintf", "vsnprintf")) + "\n")
PY
    "$T-dlltool" -d "$B/crt.def" -l "$CRT"
fi
# (the C runtime itself: nothing of it from outside, no built-in versions of its own functions)
DEFS="-D__WINESRC__ -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD"
[ -z "${RN_TRACE:-}" ] || DEFS="$DEFS -DRN_TRACE"
WINC="-I$HERE/src/net/compat -I$GEN -I$W/include -I$W/include/msvcrt"
FL="$CPU -O2 -ffunction-sections -fno-asynchronous-unwind-tables -fno-strict-aliasing $DEFS -w -Werror=implicit-function-declaration -Werror=int-conversion"

for M in "$@"; do
    P="$B/$M"; O="$B/$M.obj${RN_TRACE:+t}"
    echo "[*] $M"
    if [ ! -d "$P" ] || { [ -f "$G/$M.patch" ] && [ "$G/$M.patch" -nt "$P/.done" ]; }; then
        [ ! -d "$P" ] || find "$P" -type f -delete
        mkdir -p "$P"; cp -r "$W/dlls/$M/." "$P/"
        [ ! -f "$G/$M.patch" ] || (cd "$P" && patch -s -p1 < "$G/$M.patch")
        touch "$P/.done"
    fi
    mkdir -p "$O"; OBJS=""; DLL="$M.dll"
    # (DELAYIMPORTS: src/wine/<module>_late.c finds those functions at the first call)
    LIBS="$(sed -n 's/^IMPORTS *= *//p' "$P/Makefile.in" | tr ' ' '\n' | grep -v '^$\|\$' | grep -v "^uuid$\|^ucrtbase\|^msvcrt\|^ntdll$" | sed 's/^/-l/' | tr '\n' ' ')"
    CF="$FL"; CLIB="$CRT $MUSL $CRT"
    case "$M" in
    msvcrt)   CF="$FL -fno-builtin"; CLIB="$MUSL"; OWNLIB="$MUSL";;
    riched20) LIBS="-lusp10 $LIBS"; OWNLIB="$O/uuid.o";;       # (Wine's GDI32 has Uniscribe's functions)
    *)        OWNLIB="";;
    esac
    # a type library of its own: header for the sources, the library as a resource
    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.idl\b'); do
        n="$(basename "$s" .idl)"
        "$T-widl" -h -I "$W/include" -I "$GEN" -o "$P/$n.h" "$P/$s"
        grep -q "makedep .*typelib" "$P/$s" || continue
        "$T-widl" -t -I "$W/include" -I "$GEN" -L "$HERE/runtime/rosrt" -o "$P/$n.tlb" "$P/$s"
        echo "1 TYPELIB $n.tlb" > "$P/$n.tlb.rc"
        (cd "$P" && "$T-windres" -O coff -o "$O/$n.res.o" "$n.tlb.rc"); OBJS="$OBJS $O/$n.res.o"
    done
    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.\(c\|rc\)\b'); do
        ! grep -q "pragma makedep implib" "$P/$s" || continue        # for Wine's import library only
        o="$O/$(basename "${s%.*}")"
        case "$s" in
        *.c)  o="$o.o"
              [ -f "$o" ] && [ "$o" -nt "$P/$s" ] && [ "$o" -nt "$0" ] || "$T-gcc" -c $CF -DWDLL="\"$M\"" -I"$P" $WINC -o "$o" "$P/$s";;
        *.rc) o="$o.res.o"
              (cd "$P" && "$T-windres" --preprocessor-arg=-w -I . -I "$GEN" -I "$W/include" -O coff -o "$o" "$s");;
        esac
        OBJS="$OBJS $o"
    done
    for s in "$G/${M}"_*.c; do                                       # ours: delay-loaded functions and additions
        [ -f "$s" ] || continue
        o="$O/x$(basename "${s%.c}").o"; "$T-gcc" -c $FL $WINC -o "$o" "$s"; OBJS="$OBJS $o"
    done
    "$T-gcc" -c $FL -DWDLL="\"$M\"" $WINC -o "$O/wdbg.o" "$G/wdbg.c"
    for s in exception setjmp; do "$T-gcc" -c $FL $WINC -o "$O/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    "$T-gcc" -c $CPU -O2 -w $DEFS $WINC -o "$O/uuid.o" "$W/libs/uuid/uuid.c"
    "$T-ar" rc "$O/libwx.a" "$O"/we_*.o "$O/uuid.o"
    python3 -I "$HERE/tools/spec2def.py" "$P/$M.spec" "$(echo "$DLL" | tr a-z A-Z)" "$T-nm" "$O/$M.def" $(echo "$OBJS" | tr ' ' '\n' | grep -v '\.res\.o$') $OWNLIB
    "$T-gcc" -shared -nostdlib -o "$O/$DLL" $OBJS "$O/wdbg.o" "$O/libwx.a" "$O/$M.def" $LIBS -luuid -luser32 -ladvapi32 -lkernel32 -lntdll $CLIB -lgcc \
        -Wl,-e,_wine_entry@12 -Wl,--enable-stdcall-fixup -Wl,--gc-sections -Wl,-Map,"$O/$M.map" -s
    cp "$O/$DLL" "$OUT/$DLL"
    ls -l "$OUT/$DLL"
done
