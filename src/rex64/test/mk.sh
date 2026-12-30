#!/bin/bash
# mk.sh: the x64 test programs -> /tmp/x64/t    by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
cd "$(dirname "$0")"; O=${O:-/tmp/x64/t}; mkdir -p $O
x86_64-w64-mingw32-gcc -O1 -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start -Wl,--subsystem,console -o $O/HELLO64.EXE hello64.c -lkernel32 -lgcc
clang --target=x86_64-w64-mingw32 -O1 -fms-extensions -Wno-everything -fno-builtin -c test64.c -o $O/test64.o && x86_64-w64-mingw32-gcc -nostdlib -Wl,-e,start -Wl,--subsystem,console -o $O/TEST64.EXE $O/test64.o -lkernel32 -lntdll -lgcc && rm $O/test64.o
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start -Wl,--subsystem,windows -o $O/WIN64.EXE win64.c -luser32 -lgdi32 -lkernel32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start -Wl,--subsystem,console -o $O/PERF64.EXE perf64.c -lkernel32 -lgcc
i686-w64-mingw32-gcc -O1 -w -fno-omit-frame-pointer -fno-builtin -s -march=i586 -nostdlib -mno-stack-arg-probe -Wl,-e,_start,--subsystem,console:3.10 -o $O/STATE32.EXE state32.c -lkernel32 -luser32 -lgcc
i686-w64-mingw32-gcc -O1 -w -fno-builtin -s -march=i586 -nostdlib -mno-stack-arg-probe -Wl,-e,_start,--subsystem,console:3.10 -o $O/WHERE32.EXE where32.c -lkernel32 -luser32 -lgcc
i686-w64-mingw32-gcc -O1 -w -fno-builtin -s -march=i586 -nostdlib -mno-stack-arg-probe -Wl,-e,_start,--subsystem,console:3.10 -o $O/PING32.EXE ping.c -lkernel32 -luser32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -fno-builtin -s -nostdlib -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/PING64.EXE ping.c -lkernel32 -luser32 -lgcc
i686-w64-mingw32-gcc -O1 -w -fno-builtin -s -march=i586 -nostdlib -mno-stack-arg-probe -Wl,-e,_start,--subsystem,console:3.10 -o $O/CLOCK32.EXE clock.c -lkernel32 -luser32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -fno-builtin -s -nostdlib -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/CLOCK64.EXE clock.c -lkernel32 -luser32 -lgcc
# the test of the driver host: an x64 driver, a program that brings it
D="$(dirname "$(echo '#include <ntdef.h>' | x86_64-w64-mingw32-gcc -xc -E -M - | tr ' \\' '\n\n' | grep -m1 '/ntdef\.h$')")"
clang --target=x86_64-w64-mingw32 -O1 -fms-extensions -Wno-everything -fno-builtin -mno-stack-arg-probe -isystem $D -isystem $D/ddk -c tdrv64.c -o $O/tdrv64.o && x86_64-w64-mingw32-gcc -shared -nostdlib -s -Wl,-e,DriverEntry,--subsystem,native,--image-base,0x10000,--dynamicbase -o $O/TDRV64.SYS $O/tdrv64.o -lntoskrnl -lhal -lgcc && rm $O/tdrv64.o
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/DRV64.EXE drv64.c -lkernel32 -luser32 -ladvapi32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/VAR64.EXE var64.c -loleaut32 -lole32 -luser32 -lkernel32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/NT64.EXE nt64.c -lole32 -luser32 -lkernel32 -luuid -lgcc
python3 -I mkbad.py $O/HELLO64.EXE $O/BAD                       # damaged files that have to be refused
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/PAGE64.EXE page64.c -luser32 -lkernel32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/TP64.EXE tp64.c -lwinmm -ladvapi32 -luser32 -lkernel32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/WIC64.EXE wic64.c -lwindowscodecs -lole32 -luser32 -lkernel32 -luuid -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/IP64.EXE ip64.c -liphlpapi -lpowrprof -luser32 -lkernel32 -lmsvcrt -lgcc
x86_64-w64-mingw32-gcc -O1 -w -nostdlib -fno-builtin -mno-stack-arg-probe -Wl,-e,start,--subsystem,console -o $O/EC64.EXE ec64.c -luser32 -lkernel32 -lgcc
x86_64-w64-mingw32-gcc -O1 -w -s -o $O/JOB64.EXE job64.c -lshell32
