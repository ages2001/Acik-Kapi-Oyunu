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
