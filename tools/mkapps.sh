#!/bin/bash
# mkapps.sh OUTDIR FAMILY : builds PSE36SET.EXE, PSE36UNI.EXE, PSE36UI.EXE and PSE36UI.DLL with
# MinGW-w64 (i686), no C runtime, image version 3.10 / 4.0 so that they load on the oldest
# Windows of the family. FAMILY: NT or 2KXP32 (selects the setup build).
set -e
cd "$(dirname "$0")/.."
O=${1:-.}; FAM=${2:-NT}; CC=i686-w64-mingw32-gcc
case $FAM in NT) D=-DP36_FAM_NT; V=3; v=10 ;; 2KXP32) D=-DP36_FAM_2KXP; V=4; v=0 ;;
  *) echo "FAMILY: NT or 2KXP32"; exit 1 ;; esac
F="-O2 -Wall -fno-builtin -ffreestanding -fno-stack-protector -fno-asynchronous-unwind-tables -march=i586 -mno-sse"
U="-Wl,--major-os-version,3 -Wl,--minor-os-version,10 -Wl,--major-subsystem-version,3 -Wl,--minor-subsystem-version,10"
S="-Wl,--major-os-version,$V -Wl,--minor-os-version,$v -Wl,--major-subsystem-version,$V -Wl,--minor-subsystem-version,$v"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
i686-w64-mingw32-windres -I src/setup -i src/setup/pse36set.rc -o "$W/set.o"
$CC $F $D -nostdlib -Wl,-e,_start -Wl,--subsystem,windows $S src/setup/pse36set.c "$W/set.o" \
    -o "$O/PSE36SET.EXE" -lkernel32 -luser32 -lgdi32 -ladvapi32
$CC $F $D -DP36_UNINSTALL -nostdlib -Wl,-e,_start -Wl,--subsystem,windows $S src/setup/pse36set.c "$W/set.o" \
    -o "$O/PSE36UNI.EXE" -lkernel32 -luser32 -lgdi32 -ladvapi32
$CC $F -nostdlib -Wl,-e,_start -Wl,--subsystem,windows $U src/ui/pse36ui.c \
    -o "$O/PSE36UI.EXE" -lkernel32 -luser32 -ladvapi32
$CC $F -nostdlib -shared -Wl,-e,_DllMainCRTStartup@12 -Wl,--image-base,0x67840000 -Wl,--kill-at -Wl,--subsystem,windows $U \
    src/ui/pse36uih.c -o "$O/PSE36UI.DLL" -lkernel32 -luser32 -lgdi32 -ladvapi32
