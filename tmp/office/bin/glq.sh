#!/bin/bash
# glq.sh : quick relink of the OpenGL library after a change in rextri.c, rexwgl.c, dxras.c (the Mesa objects stay)
set -e; cd /tmp/office/mesa/src2/build/src/src; H=/home/claude/wt/office; G=$H/src/opengl; DX=$H/src/dx; B=/tmp/office/mesa/src2/build; T=i686-w64-mingw32
DEF="-DNO_FAST_MATH -DWIN32 -D_WIN32 -D_WIN32_WINNT=0x0400 -DWINVER=0x0400 -DNDEBUG -DWIN32_THREADS -D__GDI32__ -D_GDI32_ -DBUILD_GL32 -D_GLAPI_NO_EXPORTS -DMAPI_MODE_UTIL -DFEATURE_GL=1 -D__STDC_CONSTANT_MACROS"
FL="-O2 -march=i586 -mtune=generic -w -fno-strict-aliasing -fno-math-errno -fno-trapping-math -fno-ident -fno-asynchronous-unwind-tables -mno-ms-bitfields"
INC="-I. -Imapi -Imapi/glapi -Imesa -Imesa/main -Iglsl -Iglsl/glcpp -I../include -I$G -I$DX -I$H/src/common"
for f in "$G/rexwgl.c" "$G/rextri.c" "$DX/dxras.c" "$DX/dxscreen.c" "$DX/dxfmt.c"; do o="$B/o/rex_$(basename "$f" .c).o"; [ "$o" -nt "$f" ] && [ -z "$ALL" ] || $T-gcc $FL -Wall -Wno-unused -std=gnu99 $DEF $INC -c -o "$o" "$f"; done
$T-gcc -shared -static-libgcc -Wl,--subsystem,windows:3.10 -Wl,--major-os-version,3 -Wl,--minor-os-version,10 -Wl,--enable-stdcall-fixup -Wl,--disable-auto-import -Wl,--gc-sections -s -o /tmp/office/gl/OPENGL32.DLL "$B"/o/*.o "$B/opengl32.def" -lgdi32 -luser32 -lkernel32
ls -la --time-style=+%T /tmp/office/gl/OPENGL32.DLL
