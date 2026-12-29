#!/usr/bin/env bash
# mkclr.sh - RXMSCOR.DLL: REX's MSCOREE.DLL, the door to the .NET Framework (src/clr/mscoree.c)
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkclr.sh            runtime/rosrt/rxmscor.dll (x86), runtime/clr/x64/RXMSCOR.DLL (x64)
#
# Needs: mingw-w64 (i686 and x86_64).  Windows NT 3.1 and later: KERNEL32,
# USER32 and ADVAPI32 only.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; G="$HERE/src/clr"; O="$HERE/build/obj/clr"; mkdir -p "$O" "$HERE/runtime/clr/x64"
N="$(sed -n 's/^F(\([0-9]*\), "_CorExeMain", .*/\1/p' "$G/mscoree.lst")"
one() {     # one TARGET FLAGS OUT BASE
    "$1-windres" -O coff -o "$O/$1.res.o" "$G/mscoree.rc"
    if [ "$1" = x86_64-w64-mingw32 ]; then sed 's/@[0-9]* @/ @/' "$G/mscoree.def" > "$O/$1.def"; E=DllMain; else cp "$G/mscoree.def" "$O/$1.def"; E=_DllMain@12; fi
    "$1-gcc" $2 -O2 -Wall -fno-asynchronous-unwind-tables -fno-builtin -fno-toplevel-reorder -DRXM_EXEMAIN="\"$N\"" -shared -nostdlib -I"$G" -o "$3" "$G/mscoree.c" "$O/$1.res.o" "$O/$1.def" -lkernel32 -luser32 -ladvapi32 \
        -Wl,-e,$E -Wl,--enable-stdcall-fixup -Wl,--image-base,$4 -Wl,--major-os-version,4 -Wl,--minor-os-version,0 -Wl,--major-subsystem-version,4 -Wl,--minor-subsystem-version,0 -s
    ls -l "$3"
}
mkdir -p "$HERE/runtime/clr/x86"      # CLR\MSCOREE.DLL (src/clr/cordoor.c)
i686-w64-mingw32-gcc -march=i486 -Os -Wall -fno-asynchronous-unwind-tables -fno-builtin -shared -nostdlib -o "$HERE/runtime/clr/x86/MSCOREE.DLL" "$G/cordoor.c" "$G/cordoor.def" -lkernel32 -luser32 \
    -Wl,-e,_door_main@12 -Wl,--enable-stdcall-fixup -Wl,--image-base,0x79000000 -Wl,--major-os-version,3 -Wl,--minor-os-version,10 -Wl,--major-subsystem-version,3 -Wl,--minor-subsystem-version,10 -s
one i686-w64-mingw32 "-march=i586 -mtune=generic" "$HERE/runtime/rosrt/rxmscor.dll" 0x79000000
one x86_64-w64-mingw32 "" "$HERE/runtime/clr/x64/RXMSCOR.DLL" 0x79000000
