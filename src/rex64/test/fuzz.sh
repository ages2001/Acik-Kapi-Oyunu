#!/bin/bash
# fuzz.sh N SEED : the interpreter against this machine's processor (needs Wine)
cd "$(dirname "$0")"; T=${T:-/tmp/x64}
CF="-O2 -march=i586 -mno-sse -mno-mmx -mfpmath=387 -fno-strict-aliasing -mno-stack-arg-probe -fno-stack-protector -Wno-misleading-indentation"
gcc -O1 -w fuzzgen.c -o $T/fuzzgen && i686-w64-mingw32-gcc -c $CF ../r64cpu.c -o $T/fzcpu.o && i686-w64-mingw32-gcc -O1 -w fuzzchk.c $T/fzcpu.o -o $T/fuzzchk.exe || exit 1
$T/fuzzgen ${1:-20} ${2:-1} $T/v.bin $3 | tail -3
env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=$T/wp WINEARCH=win32 WINEDEBUG=-all /usr/lib/wine/wine $T/fuzzchk.exe "Z:$T/v.bin" ${4:-1} 
rm -f $T/v.bin
