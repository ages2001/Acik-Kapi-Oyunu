#!/bin/bash
# mkdrv.sh OUT [NT|2KXP32] : MinGW-w64 (i686) cross build of PSE36NT.SYS.
#   NT      src/NT     -> image and subsystem version 3.10 (Windows NT 3.1 - 4.0)
#   2KXP32  src/2KXP32 -> image and subsystem version 5.00 (Windows 2000 / XP, 32-bit)
# Needs gcc-mingw-w64-i686 with its DDK headers, binutils and python3 with pefile.
# The image keeps no uninitialized section (NT 3.1's loader does not clear one).
set -e
OUT=$(readlink -f "$1"); T=${2:-NT}
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/../src/$T" && pwd)
case $T in NT) V=3; v=10 ;; 2KXP32) V=5; v=0 ;; *) echo "target NT or 2KXP32"; exit 1 ;; esac
CC=i686-w64-mingw32-gcc
DDK=$(dirname "$(echo '#include <ntdef.h>' | $CC -xc -E -M - | tr ' \\' '\n\n' | grep -m1 '/ntdef\.h$')")/ddk
CF="-O2 -ffreestanding -fno-builtin -march=i686 -fno-asynchronous-unwind-tables -fno-stack-protector -D_WIN32_WINNT=0x0500 -Wall -Wno-unused-function"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
$CC $CF -I"$H/inc" -I"$DDK" -c "$R/pse36nt.c" -o "$W/pse36nt.o"
i686-w64-mingw32-objcopy --rename-section .bss=.data,alloc,load,contents,data "$W/pse36nt.o"
i686-w64-mingw32-windres -i "$R/pse36nt.rc" -o "$W/res.o"
cat "$H/ntoskrnl.def" "$H/ntoskrnlh.def" > "$W/nt.def"           # every NT; ntoskrnlh: the hibernation part
if [ "$T" = 2KXP32 ]; then cat "$H/ntoskrnl5.def" >> "$W/nt.def"  # Windows 2000 / XP only (power device)
else cat "$H/ntoskrnl3.def" >> "$W/nt.def"; fi                    # NT 3.1 - 4.0 (WPSLP3 hook)
i686-w64-mingw32-dlltool -d "$W/nt.def" -l "$W/libntoskrnl.a" -k
cd "$W"
$CC -shared -nostdlib -Wl,--entry,_DriverEntry@8 -Wl,--image-base,0x10000 -Wl,--file-alignment,0x200 \
  -Wl,--section-alignment,0x1000 -Wl,--subsystem,native:$V.$v -Wl,--major-os-version,$V -Wl,--minor-os-version,$v \
  -Wl,--major-subsystem-version,$V -Wl,--minor-subsystem-version,$v \
  -Wl,--disable-dynamicbase -Wl,--no-insert-timestamp -s -o pse36nt.sys pse36nt.o res.o -L. -lntoskrnl 2>&1 \
  | grep -v "stdcall-fixup\|resolving _DriverEntry" || true
python3 - pse36nt.sys <<'PY'
import pefile, sys
f = sys.argv[1]
p = pefile.PE(f); p.OPTIONAL_HEADER.DllCharacteristics = 0; p.FILE_HEADER.Characteristics = 0x10e
d = p.write(); p.close(); open(f, 'wb').write(d)
p = pefile.PE(f); p.OPTIONAL_HEADER.CheckSum = p.generate_checksum(); d = p.write(); p.close(); open(f, 'wb').write(d)
PY
cp pse36nt.sys "$OUT"
