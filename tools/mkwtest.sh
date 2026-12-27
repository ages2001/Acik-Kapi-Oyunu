#!/usr/bin/env bash
# mkwtest.sh - build Wine's own conformance tests of the DLLs tools/mkwine.sh builds
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkwtest.sh MODULE...      build/winesrc/build/wtest/<MODULE>_T.EXE  (quartz devenum qedit ...)
#
# They say what Windows does, measured by Wine's developers, function by
# function: run "QUARTZ_T dsoundrender" (no name: the list) on the system to be
# tested - through REXLDR on Windows NT 3.x - and compare the failures with
# what Wine itself has ("todo" lines are known differences of Wine).
# The sources are Wine 11.0's (LGPL 2.1 or later), unchanged.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${REX_WINE_SRC:-$HERE/build/winesrc}"; W="$SRC/wine-${WINE_VERSION:-11.0}"; B="$SRC/build"; GEN="$B/gen"; T=i686-w64-mingw32
D="-D__WINESRC__ -DWINETEST -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD -DWIN32_LEAN_AND_MEAN"
INC="-I$GEN -I$W/include -I$W/include/msvcrt"
for M in "$@"; do
    P="$W/dlls/$M/tests"; O="$B/wtest/$M"; mkdir -p "$O"; OBJS=""; L=""; N=""
    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_]*\.\(c\|rc\|idl\)\b'); do
        n="${s%.*}"
        case "$s" in
        *.c)  [ "$O/$n.o" -nt "$P/$s" ] || "$T-gcc" -c -O1 -march=i586 -w -fno-strict-aliasing -mno-stack-arg-probe $D -I"$P" -I"$W/dlls/$M" $INC -o "$O/$n.o" "$P/$s" || { echo "  ($s left out)"; continue; }
              OBJS="$OBJS $O/$n.o"; ! grep -q "START_TEST(" "$P/$s" || N="$N $n";;
        *.rc) (cd "$P" && "$T-windres" --preprocessor-arg=-w -I . -I "$GEN" -I "$W/include" -O coff -o "$O/$n.res.o" "$s"); OBJS="$OBJS $O/$n.res.o";;
        *.idl) "$T-widl" -h -I "$W/include" -I "$GEN" -o "$O/$n.h" "$P/$s";;
        esac
    done
    { echo '#define STANDALONE'; echo '#include <windows.h>'; echo '#include "wine/test.h"'
      for n in $N; do echo "extern void func_$n(void);"; done
      echo 'const struct test winetest_testlist[] = {'; for n in $N; do echo "    { \"$n\", func_$n },"; done; echo '    { 0, 0 } };'
      echo 'BOOL WINAPI DllMain(HINSTANCE i, DWORD w, LPVOID r) { return TRUE; }          /* (for wdbg.c, which the static libraries need) */'
      echo 'const char * __cdecl __wine_dbg_strdup(const char *s) { static char b[32][512]; static LONG i; char *p = b[InterlockedIncrement(&i) & 31]; lstrcpynA(p, s, 512); return p; }'; } > "$O/testlist.c"
    "$T-gcc" -c -O1 -w -DWDLL='"WTEST"' -DREX_WINEDLL $D -I"$HERE/src/net/compat" $INC -o "$O/wdbg.o" "$HERE/src/wine/wdbg.c"
    "$T-gcc" -c -O1 -march=i586 -w $D $INC -o "$O/testlist.o" "$O/testlist.c"
    "$T-gcc" -c -O1 -w $D $INC -o "$O/uuid.o" "$W/libs/uuid/uuid.c"; "$T-ar" rc "$O/libu.a" "$O/uuid.o"
    L="$(sed -n 's/^IMPORTS *= *//p' "$P/Makefile.in" | tr ' ' '\n' | grep -v '^$\|^uuid$\|[$]' | sed 's/^/-l/' | tr '\n' ' ')"
    # (import libraries MinGW does not have: from the DLL tools/mkwine.sh built)
    IL="$B/wtest/lib"; mkdir -p "$IL"
    for l in $L; do n="${l#-l}"; [ -f "$("$T-gcc" -print-file-name=lib$n.a)" ] || [ ! -f "$B/$n.obj/$n.def" ] || python3 -I "$HERE/tools/implib.py" "$B/$n.obj/$n.def" "$IL/lib$n.a" "$T-dlltool"; done
    X="$(echo "$M" | tr a-z A-Z | cut -c1-6)_T.EXE"
    "$T-gcc" -static-libgcc -o "$B/wtest/$X" $OBJS "$O/testlist.o" "$O/wdbg.o" -L"$B/lib" -L"$IL" -Wl,--start-group -lstrmbase -lstrmiids -ldxguid "$O/libu.a" $L -Wl,--end-group -luser32 -lgdi32 -ladvapi32 -lole32 -loleaut32 -lwinmm -Wl,--subsystem,console:3.10 -Wl,--enable-stdcall-fixup -s
    ls -l "$B/wtest/$X"
done
