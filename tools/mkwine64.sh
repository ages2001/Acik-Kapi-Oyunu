#!/usr/bin/env bash
# mkwine64.sh OUT MODULE... - REX64: DLLs for x64 programs from the sources of Wine 11.0 (LGPL 2.1 or later): comctl32, shlwapi ...
# by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
# They run as 64-bit code on REX64's own USER32, GDI32, KERNEL32 (build64.sh and mkcrt64.sh first).
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; SRC="${REX_WINE_SRC:-$HERE/build/winesrc}"; W="$SRC/wine-11.0"; T="${REX_MINGW64:-x86_64-w64-mingw32}"; O="$HERE/build/obj/rex64"; OUT="$1"; shift
GEN="$SRC/build/gen"; G="$HERE/src/wine"
FL="-O2 -w -ffunction-sections -fno-strict-aliasing -fno-stack-protector -mno-stack-arg-probe -D__WINESRC__ -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD -DWINE_NO_TRACE_MSGS -I$GEN -I$W/include -I$W/include/msvcrt"
for l in MSVCRT; do printf 'LIBRARY %s.DLL\nEXPORTS\n' $l > "$O/$l.x"; sed -n 's/^ "\([A-Za-z_][A-Za-z0-9_]*\)".*$/\1/p' "$O/crt/msvcrt/x.def" >> "$O/$l.x"; "$T-dlltool" -d "$O/$l.x" -l "$O/lib$l.a"; done
for M in "$@"; do
    D="$O/w_$M"; P="$W/dlls/$M"; mkdir -p "$D"; OBJ=""; X=""
    case "$M" in shlwapi) X="$W/dlls/kernelbase/path.c $W/dlls/kernelbase/string.c $W/dlls/shcore/main.c";; esac
    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.c\b') $X; do
        case "$s" in /*) f="$s";; *) f="$P/$s";; esac; o="$D/$(basename "$(dirname "$f")")_$(basename "$s" .c).o"; OBJ="$OBJ $o"
        [ "$o" -nt "$f" ] || nice "$T-gcc" -c $FL $(sed -n 's/^EXTRADEFS *= *//p' "$(dirname "$f")/Makefile.in") -DWDLL="\"$M\"" -I"$P" -o "$o" "$f"
    done
    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.rc\b'); do o="$D/$(basename "$s" .rc).res.o"; (cd "$P" && "$T-windres" --preprocessor-arg=-w -I . -I "$GEN" -I "$W/include" -O coff -o "$o" "$s"); OBJ="$OBJ $o"; done
    for s in "$HERE/src/rex64/crt/late_$M.c"; do [ ! -f "$s" ] || { "$T-gcc" -c $FL -I"$G" -I"$P" -o "$D/late2.o" "$s"; OBJ="$OBJ $D/late2.o"; }; done
    [ "$M" != comctl32 ] || { "$T-gcc" -c $FL -o "$D/late.o" "$G/comctl32_v6_late.c"; OBJ="$OBJ $D/late.o"; }
    "$T-gcc" -c -O2 -w -o "$D/dbg.o" "$HERE/src/rex64/crt/dbg.c"; "$T-gcc" -c -o "$D/alias.o" "$HERE/src/rex64/crt/alias.c"; "$T-gcc" -c $FL -o "$D/exc.o" "$W/dlls/winecrt0/exception.c"
    python3 -I "$HERE/tools/spec2def.py" "$P/$M.spec" "$(echo "$M" | tr a-z A-Z | cut -c1-8).DLL" "$T-nm" "$D/x.def" $(echo $OBJ | tr ' ' '\n' | grep -v '\.res\.o$') > "$D/def.txt" || { tail -5 "$D/def.txt"; exit 1; }
    [ ! -f "$HERE/src/rex64/crt/add_$M.lst" ] || cat "$HERE/src/rex64/crt/add_$M.lst" >> "$D/x.def"
    F="$(echo "$M" | tr a-z A-Z | cut -c1-8).DLL"
    E=DllMain; ! grep -q "WINAPI RexEntry" "$HERE/src/rex64/crt/late_$M.c" 2>/dev/null || E=RexEntry
    "$T-gcc" -shared -nostdlib -s -o "$OUT/$F" $OBJ "$D/dbg.o" "$D/alias.o" "$D/exc.o" "$D/x.def" -Wl,-e,$E -Wl,--exclude-all-symbols -Wl,--gc-sections -Wl,--allow-multiple-definition -Wl,--image-base,0x$(printf '%x' $((0x11600000 + 0x$(printf %s "$M" | md5sum | cut -c1-2) * 0x100000))) -Wl,--start-group "$O/libMSVCRT.a" "$O/libOLE32.a" "$O/libOLEAUT32.a" "$O/libSHELL32.a" "$O/libUSER32.a" "$O/libGDI32.a" "$O/libADVAPI32.a" "$O/libIMM32.a" "$O/libKERNEL32.a" "$O/libNTDLL.a" -Wl,--end-group -luuid -lgcc
    ls -l "$OUT/$F"
done
