#!/usr/bin/env bash
# RetroExtender - REX64: x64 programs on 32-bit Windows (REX64.EXE, SYSTEM64\*.DLL, REX64.SYS)
# by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
set -eu
S="$(cd "$(dirname "$0")" && pwd)"; R="$(cd "$S/../.." && pwd)"; O="$R/build/obj/rex64"; B="$R/bin/x86"
CC32="${REX_MINGW32:-i686-w64-mingw32}-gcc"; CC64="${REX_MINGW64:-x86_64-w64-mingw32}-gcc"
mkdir -p "$O" "$B/SYSTEM64"
python3 -I "$R/tools/mk64.py" "$O" "$CC64"
F="-O2 -march=i586 -mtune=generic -mno-sse -mno-mmx -mfpmath=387 -fno-strict-aliasing -ffreestanding -fno-asynchronous-unwind-tables -mno-stack-arg-probe -fno-stack-protector -fno-tree-loop-distribute-patterns -Wall -Wno-misleading-indentation -Wno-implicit-fallthrough -Wno-format -Wno-array-bounds -Wno-unused-value -I$O -I$S"
OBJ=""
for f in "$S"/*.c "$O/r64tab.c"; do o="$O/$(basename "${f%.c}").obj"; "$CC32" -c $F "$f" -o "$o"; OBJ="$OBJ $o"; done
L="-nostdlib -Wl,--image-base,0x6E000000 -Wl,--major-os-version,3,--minor-os-version,10 -Wl,-e,_r64_start -Wl,--enable-stdcall-fixup -Wl,--stack,0x100000 -Wl,--dynamicbase -Wl,--disable-nxcompat"
"$CC32" $L -Wl,--subsystem,console:3.10 -o "$B/REX64.EXE" $OBJ -lkernel32 -lgcc
"$CC32" $L -Wl,--subsystem,windows:3.10 -o "$B/REX64W.EXE" $OBJ -lkernel32 -lgcc
for f in "$O"/*.DLL; do cp "$f" "$B/SYSTEM64/"; done
ls -l "$B"/REX64*.EXE | awk '{print $5, $9}'
