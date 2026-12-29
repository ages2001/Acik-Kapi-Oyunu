#!/usr/bin/env bash
# RetroExtender - REX64: x64 programs on 32-bit Windows (REX64.EXE, SYSTEM64\*.DLL, REX64.SYS)
# by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
set -eu
S="$(cd "$(dirname "$0")" && pwd)"; R="$(cd "$S/../.." && pwd)"; O="$R/build/obj/rex64"; B="$R/bin/x86"
CC32="${REX_MINGW32:-i686-w64-mingw32}-gcc"; CC64="${REX_MINGW64:-x86_64-w64-mingw32}-gcc"
mkdir -p "$O" "$B/SYSTEM64"
python3 -I "$R/tools/mk64.py" "$O" "$CC64"
F="-O2 -march=i586 -mtune=generic -mno-sse -mno-mmx -mfpmath=387 -fno-strict-aliasing -ffreestanding -fno-asynchronous-unwind-tables -mno-stack-arg-probe -fno-stack-protector -fno-tree-loop-distribute-patterns -Wall -Wno-misleading-indentation -Wno-implicit-fallthrough -Wno-format -Wno-array-bounds -Wno-unused-value -I$O -I$S -I$R/include -I$R/src/common"
OBJ=""
for f in "$S"/*.c "$O/r64tab.c"; do o="$O/$(basename "${f%.c}").obj"; "$CC32" -c $F "$f" -o "$o"; OBJ="$OBJ $o"; done
"${REX_MINGW32:-i686-w64-mingw32}-windres" -I "$S" "$S/cc6.rc" -O coff -o "$O/cc6.res.o"; OBJ="$OBJ $O/cc6.res.o"
L="-nostdlib -s -Wl,--image-base,0x6E000000 -Wl,--major-os-version,3,--minor-os-version,10 -Wl,-e,_r64_start -Wl,--enable-stdcall-fixup -Xlinker --stack -Xlinker 0x400000,0x180000 -Wl,--dynamicbase -Wl,--disable-nxcompat"
"$CC32" $L -Wl,--subsystem,console:3.10 -o "$B/REX64.EXE" $OBJ -luser32 -lgdi32 -ladvapi32 -lkernel32 -lgcc
"$CC32" $L -Wl,--subsystem,windows:3.10 -o "$B/REX64W.EXE" $OBJ -luser32 -lgdi32 -ladvapi32 -lkernel32 -lgcc
# REX64.SYS: the driver for processors with long mode (nothing in it is newer than NT 3.1)
nasm -f bin -o "$O/r64sw.bin" "$S/sys/r64sw.asm"
python3 -I -c "import sys; b=open(sys.argv[1],'rb').read(); open(sys.argv[2],'w').write('static const unsigned int r64sw[] = {'+','.join('0x%x'%int.from_bytes(b[i:i+4],'little') for i in range(0,len(b),4))+'};\n')" "$O/r64sw.bin" "$O/r64swb.h"
DDK="$(dirname "$(echo '#include <ntdef.h>' | "$CC32" -xc -E -M - | tr ' \\' '\n\n' | grep -m1 '/ntdef\.h$')")/ddk"
"$CC32" -c -O2 -ffreestanding -fno-builtin -march=i686 -mno-sse -mno-mmx -fno-asynchronous-unwind-tables -fno-stack-protector -mno-stack-arg-probe -fno-strict-aliasing -fno-tree-loop-distribute-patterns -Wall -Wno-misleading-indentation -I"$DDK" -I"$O" "$S/sys/r64sys.c" -o "$O/r64sys.o"
i686-w64-mingw32-objcopy --rename-section .bss=.data,alloc,load,contents,data "$O/r64sys.o"         # (NT 3.1 does not clear a section without contents)
i686-w64-mingw32-dlltool -k -d "$S/sys/r64sys.def" -l "$O/libnt64.a"
"$CC32" -shared -nostdlib -s -Wl,--entry,_DriverEntry@8 -Wl,--image-base,0x10000 -Wl,--subsystem,native:3.10 -Wl,--major-os-version,3,--minor-os-version,10 -Wl,--disable-dynamicbase -o "$B/REX64.SYS" "$O/r64sys.o" "$O/libnt64.a" 2>&1 | grep -v "stdcall-fixup\|resolving _Driver" || true
python3 -I -c "import pefile,sys; f=sys.argv[1]; p=pefile.PE(f); p.OPTIONAL_HEADER.DllCharacteristics=0; p.OPTIONAL_HEADER.CheckSum=0; d=p.write(); p.close(); open(f,'wb').write(d); p=pefile.PE(f); p.OPTIONAL_HEADER.CheckSum=p.generate_checksum(); d=p.write(); p.close(); open(f,'wb').write(d)" "$B/REX64.SYS"
# the driver host: an x64 program with everything drivers ask NTOSKRNL.EXE and HAL.DLL for
DDK64="$(dirname "$(echo '#include <ntdef.h>' | "$CC64" -xc -E -M - | tr ' \\' '\n\n' | grep -m1 '/ntdef\.h$')")/ddk"; DO=""
for f in host kern; do "$CC64" -c -O2 -w -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -fno-strict-aliasing -fno-tree-loop-distribute-patterns -I"$DDK64" "$S/drv/$f.c" -o "$O/drv_$f.o"; DO="$DO $O/drv_$f.o"; done
"$CC64" -nostdlib -s -Wl,-e,start -Wl,--subsystem,windows -Wl,--dynamicbase -o "$B/SYSTEM64/REX64DRV.EXE" $DO "$O/libKERNEL32.a" "$O/libADVAPI32.a" "$O/libNTDLL.a"
# DirectX: src/dx as 64-bit code -> SYSTEM64\REXDX.DLL; D3D9, D3D8, DDRAW, DSOUND, DINPUT ... lead there (api/*.lst)
mkdir -p "$O/dx"; DX=""; DXF="-O2 -w -ffast-math -fno-strict-aliasing -mno-stack-arg-probe -fno-stack-protector -Werror=int-conversion -Werror=pointer-to-int-cast -Werror=int-to-pointer-cast -Werror=implicit-function-declaration -D__USE_MINGW_ANSI_STDIO=0 -I$R/src/common -I$R/src/dx"
"$CC64" -c -O2 -fno-builtin "$S/crt/dxmath.c" -o "$O/dx/dxmath.o"; DX="$O/dx/dxmath.o"
for f in "$R"/src/dx/*.c; do o="$O/dx/$(basename "${f%.c}").o"; DX="$DX $o"; [ "$o" -nt "$f" ] && [ -z "$(find "$R"/src/dx -name '*.h' -newer "$o")" ] || "$CC64" -c $DXF "$f" -o "$o"; done
for k in sse x87; do o="$O/dx/sm$k.o"; DX="$DX $o"; [ "$o" -nt "$R/src/dx/sm/smcore.c" ] || "$CC64" -c -O3 -w -ffreestanding -fno-math-errno -fno-trapping-math -fno-signed-zeros -fno-strict-aliasing "-DSM(x)=${k}_##x" "$R/src/dx/sm/smcore.c" -o "$o"; done
bash "$R/build/mkdef.sh" x86_64-w64-mingw32-nm "$R/src/dx/exports.txt" REXDX.DLL "$O/dx/REXDX.def" $DX
printf 'LIBRARY MSVCRT.DLL\nEXPORTS\n' > "$O/dx/crt.def"; python3 -I -c "import pefile, sys; p = pefile.PE(sys.argv[1], fast_load=True); p.parse_data_directories([0]); print('\n'.join(' ' + e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name and not e.name.startswith(b'?')))" "$R/runtime/rex64/MSVCRT.DLL" >> "$O/dx/crt.def"; x86_64-w64-mingw32-dlltool -d "$O/dx/crt.def" -l "$O/dx/libcrt64.a"
"$CC64" -shared -nostdlib -s -Wl,--image-base,0x12600000 -Wl,-e,DllMain -Wl,--disable-auto-import -o "$O/REXDX.DLL" $DX "$O/dx/REXDX.def" "$O/libUSER32.a" "$O/libGDI32.a" "$O/libADVAPI32.a" "$O/libWINMM.a" "$O/libKERNEL32.a" "$O/libNTDLL.a" "$O/dx/libcrt64.a" -ldxguid -ldinput -luuid -lgcc
for f in "$O"/*.DLL "$O"/*.OCX "$R"/runtime/rex64/*.DLL "$R"/runtime/gl64/*.DLL; do [ ! -f "$f" ] || cp "$f" "$B/SYSTEM64/"; done      # (the second: from Wine, tools/mkrex64.sh; the third: Mesa, tools/mkgl64.sh)
[ ! -f "$R/runtime/dwrite/x64/REXDW.DLL" ] || cp "$R/runtime/dwrite/x64/REXDW.DLL" "$B/SYSTEM64/DWRITE.DLL"        # DirectWrite: Wine's with FreeType (tools/mkdwrite.sh)
[ ! -f "$R/runtime/net/x64/REXNET.DLL" ] || cp "$R/runtime/net/x64/REXNET.DLL" "$B/SYSTEM64/"        # Internet, TLS, certificates (tools/mknet.sh); WININET, WINHTTP, CRYPT32 ... lead there
ls -l "$B"/REX64* | awk '{print $5, $9}'
