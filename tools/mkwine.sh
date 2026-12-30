#!/usr/bin/env bash
# mkwine.sh - build runtime DLLs of runtime/rosrt/ from Wine's sources
# by the Retro Driver Consortium (initial development: ages2001)
#
#   tools/mkwine.sh MODULE...            (gdiplus, msi, mspatcha, msvcrt, riched20, windowscodecs; DirectShow: quartz, devenum, msdmo, qedit ...; rexnls; rxrpcss; prog_cmd, prog_findstr, prog_start ... for runtime/cmd)
#   RN_TRACE=1 tools/mkwine.sh MODULE    with Wine's TRACE lines (REX_TRACE and REX_WINETRACE=1)
#
# runtime/rosrt/ has the DLLs a Windows before 2000 / XP lacks, from ReactOS
# 0.4.15 - which took them from Wine some years ago.  A module built here
# comes from Wine 11.0 (LGPL 2.1 or later) and takes the place of the older
# one: a plain DLL for Pentium and later that imports MSVCRT.DLL and the
# system's DLLs.  src/wine/<module>.patch, where there is one, says what is
# changed and why.
#
# Needs: mingw-w64 (gcc, widl, windres), curl, tar, patch, python3.  Sources in
# $REX_WINE_SRC (default build/winesrc): wine-11.0.tar.xz of https://dl.winehq.org/wine/source/
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${REX_WINE_SRC:-$HERE/build/winesrc}"
WV="${WINE_VERSION:-11.0}"
OUT="${OUT:-$HERE/runtime/rosrt}"
T="${T:-i686-w64-mingw32}"
CPU="${CPU--march=i586 -mtune=generic}"
G="$HERE/src/wine"
W="$SRC/wine-$WV"
mkdir -p "$SRC"
NEED=""; for M in "$@"; do case "$M" in rxshview|rxrpcss|*.tlb|prog_*) continue;; esac; [ "$M" != rxstg ] || { M=ole32; [ -d "$W/dlls/coml2" ] || NEED=1; }; [ "$M" != rexnls ] || { M=kernelbase; [ -s "$W/nls/sortdefault.nls" ] || NEED=1; }; [ -d "$W/dlls/$M" ] || NEED=1; done
if [ -n "$NEED" ] || [ ! -d "$W/libs/musl" ]; then
    [ -s "$SRC/wine-$WV.tar.xz" ] || curl -fsSL -m 900 -o "$SRC/wine-$WV.tar.xz" "https://dl.winehq.org/wine/source/${WV%.*}.0/wine-$WV.tar.xz"
    tar -C "$SRC" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/dlls" "wine-$WV/include" "wine-$WV/libs" "wine-$WV/nls" "wine-$WV/COPYING.LIB" "wine-$WV/AUTHORS"
fi
B="$SRC/build"; GEN="$B/gen"; mkdir -p "$GEN"
# headers from Wine's IDL (fragments and what this widl cannot read are not needed)
if [ ! -f "$GEN/.done" ]; then
    for f in "$W"/include/*.idl; do
        b="$(basename "$f" .idl)"; case "$b" in windows.*) continue;; esac
        "$T-widl" -h -I "$W/include" -I "$GEN" -o "$GEN/$b.h" "$f" 2>/dev/null || true
    done
    for f in "$GEN"/.x*; do [ ! -f "$f" ] || unlink "$f"; done
    touch "$GEN/.done"
fi
if [ ! -f "$GEN/wine/.done" ]; then
    mkdir -p "$GEN/wine"
    for f in "$W"/include/wine/*.idl; do "$T-widl" -h -I "$W/include" -I "$GEN" -o "$GEN/wine/$(basename "$f" .idl).h" "$f" 2>/dev/null || true; done
    touch "$GEN/wine/.done"
fi
# the templates of .X files (D3DX9, D3DXOF): made by a small tool of Wine's, built here for this machine
if [ ! -s "$GEN/rmxftmpl.h" ]; then
    XT="$B/xftmpl"; mkdir -p "$XT"
    tar -C "$XT" --strip-components=2 -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/tools/make_xftmpl.c" "wine-$WV/tools/tools.h" && echo '#define __WINE_CONFIG_H' > "$XT/config.h" \
        && ${HOSTCC:-gcc} -O1 -w -I"$XT" -idirafter "$W/include" -o "$XT/make_xftmpl" "$XT/make_xftmpl.c" && "$XT/make_xftmpl" -H -o "$GEN/rmxftmpl.h" "$W/include/rmxftmpl.x" || echo "  (rmxftmpl.h: not made - D3DX9 and D3DXOF need it)"
fi
# Wine's own code reads the last error, the thread's and the process's number and the heap out of the thread block
# (inline functions in winbase.h: TEB + 34h, 24h, 20h, 30h).  On Windows 95 / 98 / ME other things are there: + 34h are
# the flags of the kernel's thread object, so every SetLastError() changed those and GetLastError() read them.  The
# functions of KERNEL32 are right everywhere: this copy of the header, first in the search path, has no such inlines.
noteb() { [ -s "$2/winbase.h" ] || sed 's/^#elif defined(__WINESRC__)$/#elif 0   \/* (no thread block: tools\/mkwine.sh) *\//' "$1/winbase.h" > "$2/winbase.h"; ! grep -q '^#elif defined(__WINESRC__)' "$2/winbase.h"; }
noteb "$W/include" "$GEN"
# C99 mathematics MSVCRT.DLL does not have (sincos, fmax, erf ...): musl's, as Wine ships it (MIT licence)
MUSL="$B/libmusl.a"
if [ ! -s "$MUSL" ]; then
    mkdir -p "$B/musl"
    for s in "$W"/libs/musl/src/math/*.c; do
        "$T-gcc" -c $CPU -O2 -w -ffunction-sections -fno-builtin -fno-asynchronous-unwind-tables -D_ACRTIMP= -D_CRTIMP= -D_UCRT -I"$W/libs/musl/src/internal" \
            -I"$W/include/msvcrt" -I"$W/include" -o "$B/musl/$(basename "$s" .c).o" "$s" || echo "  (musl: $(basename "$s") left out)"
    done
    "$T-gcc" -c $CPU -O2 -w -D_ACRTIMP= -D_CRTIMP= -D_MSVCR_VER=0 -I"$W/include/msvcrt" -I"$W/include" -o "$B/musl/wmath.o" "$G/wmath.c"
    "$T-ar" rc "$MUSL" "$B"/musl/*.o
fi
if [ "$G/wmath.c" -nt "$B/musl/wmath.o" ]; then               # (ours has more by now)
    "$T-gcc" -c $CPU -O2 -w -D_ACRTIMP= -D_CRTIMP= -D_MSVCR_VER=0 -I"$W/include/msvcrt" -I"$W/include" -o "$B/musl/wmath.o" "$G/wmath.c"; "$T-ar" r "$MUSL" "$B/musl/wmath.o"
fi
# MSVCRT.DLL under the names it exports (the import library of mingw-w64 leaves out pow, exp, fmod ...)
CRT="$B/libcrt.a"
if [ ! -s "$CRT" ]; then
    python3 -I - "$HERE/runtime/rosrt/msvcrt.dll" "$B/crt.def" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read(); pe = struct.unpack_from("<I", d, 0x3C)[0]
n, osz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
sec = [struct.unpack_from("<IIII", d, pe + 24 + osz + 40 * i + 8) for i in range(n)]
off = lambda r: next(r - va + p for vs, va, rs, p in sec if va <= r < va + max(vs, rs))
e = off(struct.unpack_from("<I", d, pe + 24 + 96)[0]); cnt = struct.unpack_from("<I", d, e + 24)[0]; t = off(struct.unpack_from("<I", d, e + 32)[0])
names = [d[(o := off(struct.unpack_from("<I", d, t + 4 * i)[0])):d.index(b"\0", o)].decode() for i in range(cnt)]
DATA = {"_acmdln", "_wcmdln", "_iob", "_environ", "_wenviron", "_fmode", "_commode", "_pctype", "_pwctype", "_sys_nerr", "_HUGE", "_mbctype", "_mbcasemap", "_timezone", "_daylight", "_tzname", "__argc", "__argv", "__wargv", "__mb_cur_max", "_osver", "_winver", "_winmajor", "_winminor", "_pgmptr", "_wpgmptr", "_adjust_fdiv", "_dstbias", "__initenv", "__winitenv", "_fileinfo", "_cpumode"}
open(sys.argv[2], "w").write("LIBRARY msvcrt.dll\nEXPORTS\n" + "\n".join("%s%s" % (x, " DATA" if x in DATA else "") for x in names if not x.startswith("?") and x not in ("snprintf", "vsnprintf")) + "\n")
PY
    "$T-dlltool" -d "$B/crt.def" -l "$CRT"
fi
# (the C runtime itself: nothing of it from outside, no built-in versions of its own functions)
DEFS="-D__WINESRC__ -D_MSVCR_VER=0 -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -D__WINE_PE_BUILD -DREX_WINEDLL -DREX_NOTEB"
[ -z "${RN_TRACE:-}" ] || DEFS="$DEFS -DRN_TRACE"
WINC="-I$HERE/src/net/compat -I$GEN -I$W/include -I$W/include/msvcrt"
FL="$CPU -O2 -ffunction-sections -fno-asynchronous-unwind-tables -fno-strict-aliasing $DEFS -Werror=implicit-function-declaration -Werror=int-conversion"
# (-w would switch off those two checks as well: MSDMO called a swprintf nobody had declared, and got MSVCRT.DLL's older one)
compile() { "$T-gcc" -c "$@" 2> "$B/warnings.txt" || { grep -m3 -A6 "error" "$B/warnings.txt"; return 1; }; }
# update NEW OLD: only files that differ are copied (what did not change is not compiled again);
# OLD/.hdr is newer than objects made before a header changed
update() {
    local f
    mkdir -p "$2"; [ -f "$2/.hdr" ] || touch "$2/.hdr"
    (cd "$1" && find . -type f ! -path "./tests/*") | while read -r f; do
        ! cmp -s "$1/$f" "$2/$f" || continue
        mkdir -p "$(dirname "$2/$f")"; cp "$1/$f" "$2/$f"
        case "$f" in *.h|*.idl) touch "$2/.hdr";; esac
    done
}
# Wine's own static libraries (libs/): DirectShow's base classes, the ids of classes and interfaces
wlib() {
    local n="$1" s d="$B/l_$1${RN_TRACE:+t}"
    [ -d "$W/libs/$n" ] || return 1
    mkdir -p "$d.new" "$LIBD"
    [ ! -s "$LIBD/lib$n.a" ] || [ "$G/$n.patch" -nt "$LIBD/lib$n.a" ] || return 0
    for s in "$W/libs/$n"/*.c "$W/libs/$n"/src/*.c; do [ -f "$s" ] || continue; sed '/DebugInfo->Spare\[0\] *=/d' "$s" > "$d.new/$(basename "$s")"; done         # (a field of Windows NT's critical sections only)
    [ ! -f "$G/$n.patch" ] || (cd "$d.new" && patch -s -p1 < "$G/$n.patch")
    update "$d.new" "$d"; find "$d.new" -type f -delete
    for s in "$d"/*.c; do [ "${s%.c}.o" -nt "$s" ] && [ "${s%.c}.o" -nt "$d/.hdr" ] || compile $FL $WINC $(sed -n 's/^EXTRADEFS *= *//p' "$W/libs/$n/Makefile.in") -I"$W/libs/$n/inc" -o "${s%.c}.o" "$s"; done
    "$T-ar" rc "$LIBD/lib$n.a" "$d"/*.o
}
LIBD="$B/lib${RN_TRACE:+t}"; mkdir -p "$LIBD"
# the picture libraries (libs/tiff, jpeg, png, zlib): plain C, in the files Makefile.in names
plib() {
    local n s d o
    for n in "$@"; do
        d="$B/p_$n"; mkdir -p "$d" "$LIBD"
        for s in $(sed -n '/^SOURCES/,$p' "$W/libs/$n/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.c\b'); do
            o="$d/$(basename "${s%.c}").o"
            [ -f "$o" ] || compile $CPU -O2 -w -ffunction-sections -fno-asynchronous-unwind-tables -D_ACRTIMP= -D_CRTIMP= -D_MSVCR_VER=0 -D__WINE_PE_BUILD $PINC $WINC -o "$o" "$W/libs/$n/$s"
        done
        "$T-ar" rc "$LIBD/libw$n.a" "$d"/*.o
    done
}
# an import library from Wine's list of a DLL's functions, where mingw-w64 has none
ilib() { mkdir -p "$LIBD"; [ -s "$LIBD/lib$1.a" ] || REX_WINE_SRC="$SRC" python3 -I -c "import sys; sys.path.insert(0, '$HERE/tools'); import mkwtest as m; m.OUT = '$LIBD'; m.implib('$1')"; }
PINC="-DFAR= -DZ_SOLO -I$W/libs/tiff/libtiff -I$W/libs/jpeg -I$W/libs/png -I$W/libs/zlib"

# a library Wine carries for a module ("$(ZLIB_PE_LIBS)": libs/zlib), as libNAME.a;
# what a source that uses it is compiled with (Wine's configure: ZLIB_PE_CFLAGS ...)
libcf() {
    printf %s "-I$W/libs/$1 -I$W/libs/$1/include "
    case "$1" in zlib) printf %s "-DFAR= -DZ_SOLO";; xml2) printf %s "-DLIBXML_STATIC";; xslt) printf %s "-DLIBXSLT_STATIC -DLIBEXSLT_STATIC -I$W/libs/xslt/libxslt -I$W/libs/xml2/include -DLIBXML_STATIC";; vkd3d) printf %s "-include $G/vkd3d.h -DLIBVKD3D_SOURCE -I$W/libs/vkd3d/include/private -I$W/libs/vkd3d/libs/vkd3d-shader";; mpg123) printf %s "-I$W/libs/mpg123/src/include -I$W/libs/mpg123/src/compat";;
        fluidsynth) for d in bindings drivers midi rvoice sfloader synth utils; do printf %s " -I$W/libs/fluidsynth/src/$d"; done;; esac
}
mklib() {
    local L="$W/libs/$1" A="$B/lib_$1.a" s o x D
    [ ! -s "$A" ] || [ "$G/$1.patch" -nt "$A" ] || return 0
    [ -d "$L" ] || { tar -C "$SRC" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/libs/$1"; }
    if [ -f "$G/$1.patch" ]; then                             # changed here (src/wine/<library>.patch): a copy
        o="$B/$1.src"; [ ! -d "$o" ] || find "$o" -type f -delete
        mkdir -p "$o"; cp -r "$L/." "$o/"; (cd "$o" && patch -s -p1 < "$G/$1.patch"); L="$o"
    fi
    D="$(sed -e ':a' -e '/\\$/N; s/\\\n//; ta' "$L/Makefile.in" | sed -n 's/^EXTRADEFS *= *//p')"; mkdir -p "$B/$1.lib"        # (a list may go over several lines)
    case "$1" in fluidsynth|xml2|xslt) D="$D -U__WINESRC__";; esac       # (glib.h wants winsock.h, libxml2 strncpy)
    for s in $(sed -n '/^SOURCES/,$p' "$L/Makefile.in" | grep -o '[A-Za-z0-9_/-]*\.y\b'); do      # (parsers: the HLSL compiler of VKD3D; their headers first)
        bison -Wno-other --defines="$B/$1.lib/$(basename "${s%.y}").tab.h" -o "$B/$1.lib/$(basename "${s%.y}").tab.c" "$L/$s"
    done
    for s in $(sed -n '/^SOURCES/,$p' "$L/Makefile.in" | grep -o '[A-Za-z0-9_/-]*\.\(c\|y\|l\)\b'); do
        case "$s" in libs/vkd3d/*|libs/vkd3d-utils/reflection.c) continue;; esac           # (Direct3D 12 on Vulkan: not here)
        o="$B/$1.lib/$(echo "${s%.*}" | tr / _)"; x=""; case "$s" in libs/vkd3d-utils/*) x=-DREX_VKD3D_UTILS;; esac
        case "$s" in
        *.c) [ "$o.o" -nt "$L/$s" ] || compile $FL $D $x $(libcf "$1") -I"$L/src" $WINC -o "$o.o" "$L/$s";;
        *.y) compile $FL $D $(libcf "$1") -I"$B/$1.lib" $WINC -o "$o.tab.o" "$B/$1.lib/$(basename "${s%.y}").tab.c";;
        *.l) flex -o "$B/$1.lib/$(basename "${s%.l}").yy.c" "$L/$s"
             compile $FL $D $(libcf "$1") -I"$B/$1.lib" $WINC -o "$o.yy.o" "$B/$1.lib/$(basename "${s%.l}").yy.c";;
        esac
    done
    "$T-ar" rc "$A" "$B/$1.lib"/*.o
}
# REXNLS.DLL: no module of Wine's but the language part of KERNELBASE, with that of
# NTDLL and the data files (src/wine/rexnls.c, rexnls2.c, rexnls.lst)
mknls() {
    local d="$B/rexnls" f="$CPU -O2 -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables -fno-strict-aliasing -fno-builtin -fno-tree-loop-distribute-patterns -w" i
    mkdir -p "$d"; cp "$W/dlls/kernelbase/locale.c" "$d/locale.c"; (cd "$d" && patch -s -p1 < "$G/rexnls.patch")
    { echo "/* which order each language has: from Wine's kernelbase.rgs */"; echo 'static const struct { const WCHAR *name; GUID guid; } sort_ids[] = {'; echo '    { L"", { 1, 0x57ee, 0x1e5c, { 0x00, 0xb4, 0xd0, 0x00, 0x0b, 0xb1, 0xe1, 0x1e } } },'
      sed -n "s/^ *val '\([^']*\)' = s '{\(0000[0-9a-f]*\)-57ee-1e5c-00b4-d0000bb1e11e}'.*/    { L\"\1\", { 0x\2, 0x57ee, 0x1e5c, { 0x00, 0xb4, 0xd0, 0x00, 0x0b, 0xb1, 0xe1, 0x1e } } },/p" "$W/dlls/kernelbase/kernelbase.rgs"; echo '};'; } > "$d/sortids.h"
    compile $f $DEFS -include "$G/rexnls.h" $WINC -I"$d" -I"$W/dlls/kernelbase" -o "$d/kb.o" "$G/rexnls.c"
    compile $f $DEFS -DREXNLS_NTDLL -include "$G/rexnls.h" $WINC -I"$W/dlls/ntdll" -o "$d/nt.o" "$W/dlls/ntdll/locale.c"
    compile $f -o "$d/own.o" "$G/rexnls2.c"
    i=0; for s in locale sortdefault normnfc normnfd normnfkc normnfkd normidna; do i=$((i + 1)); echo "$i RCDATA \"$W/nls/$s.nls\""; done > "$d/data.rc"
    "$T-windres" "$d/data.rc" -o "$d/data.o"
    { echo "LIBRARY REXNLS.DLL"; echo EXPORTS; "$T-nm" "$d/kb.o" "$d/nt.o" | sed -n 's/^.* T _\([A-Za-z]*\)\(@[0-9]*\)$/\1 = \1\2/p' | while read -r n r; do ! tr ' ' '\n' < "$G/rexnls.lst" | grep -qx "$n" || echo "$n $r"; done; } > "$d/rexnls.def"
    "$T-gcc" -shared -nostdlib -o "$OUT/rexnls.dll" "$d/kb.o" "$d/nt.o" "$d/own.o" "$d/data.o" "$d/rexnls.def" -Wl,-e,_DllMain@12 -Wl,--gc-sections -Wl,--enable-stdcall-fixup -Wl,--image-base,0x6C000000 -s -ladvapi32 -lkernel32 -lgcc
    ls -l "$OUT/rexnls.dll"
}
# RXRPCSS.DLL: the server of the running object table (Wine's programs/rpcss) with a start of its own (src/wine/rxrpcss.c)
mkrpcss() {
    local d="$B/rxrpcss" f="$CPU -O2 -ffunction-sections -fno-asynchronous-unwind-tables -fno-strict-aliasing $DEFS -DWDLL=\"rxrpcss\"" s
    mkdir -p "$d"
    [ -s "$SRC/programs/wine-$WV/programs/rpcss/irotp.c" ] || { mkdir -p "$SRC/programs"; tar -C "$SRC/programs" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/programs/rpcss"; }
    cp "$SRC/programs/wine-$WV/programs/rpcss/"* "$d/"
    sed -i 's/^static CRITICAL_SECTION csRunningObjectTable = .*/static CRITICAL_SECTION csRunningObjectTable = { NULL, -1, 0, 0, 0, 0 };/; /^static CRITICAL_SECTION csRunningObjectTable;$/d; /^static CRITICAL_SECTION_DEBUG critsect_debug/,/^};/d' "$d/irotp.c"
    sed -i 's/^static CRITICAL_SECTION csEpm = .*/static CRITICAL_SECTION csEpm = { NULL, -1, 0, 0, 0, 0 };/; /^static CRITICAL_SECTION csEpm;$/d; /^static CRITICAL_SECTION_DEBUG critsect_debug/,/^};/d' "$d/epmp.c"
    # (the classes of running programs - CoRegisterClassObject: the part of rpcss_main.c without the service)
    sed '/^static RPC_STATUS RPCSS_Initialize/,$d; s/^WINE_DEFAULT_DEBUG_CHANNEL.*//; /^static WCHAR rpcssW/d; /^static HANDLE exit_event/d; /^static SERVICE_STATUS_HANDLE/d' "$d/rpcss_main.c" > "$d/irpcssp.c"
    for s in irot epm irpcss; do
        "$T-widl" --win32 -Oicf -h -I "$d" -I "$GEN" -I "$W/include" -o "$d/$s.h" "$d/$s.idl"
        "$T-widl" --win32 -Oicf -s -I "$d" -I "$GEN" -I "$W/include" -o "$d/${s}_s.c" "$d/$s.idl"
        compile $f -DEH_UNWINDING=2 -DEH_EXIT_UNWIND=4 -DEH_NESTED_CALL=16 -I"$d" $WINC -o "$d/${s}_s.o" "$d/${s}_s.c"
    done
    compile $f -I"$d" $WINC -o "$d/rxrpcss.o" "$G/rxrpcss.c"
    compile $f -I"$d" $WINC -o "$d/epmp.o" "$d/epmp.c"
    compile $f $WINC -o "$d/wdbg.o" "$G/wdbg.c"
    for s in exception setjmp; do compile $f $WINC -o "$d/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    printf 'LIBRARY RXRPCSS.DLL\nEXPORTS\nRpcssMain = RpcssMain@16\n' > "$d/rxrpcss.def"
    "$T-gcc" -shared -nostdlib -o "$OUT/rxrpcss.dll" "$d/rxrpcss.o" "$d/epmp.o" "$d/irot_s.o" "$d/epm_s.o" "$d/irpcss_s.o" "$d/wdbg.o" "$d/we_exception.o" "$d/we_setjmp.o" "$d/rxrpcss.def" \
        -Wl,-e,_wine_entry@12 -Wl,--gc-sections -Wl,--enable-stdcall-fixup -Wl,-Map,"$d/rxrpcss.map" -s -lrpcrt4 -luser32 -ladvapi32 -lkernel32 -lntdll "$CRT" -lgcc
    ls -l "$OUT/rxrpcss.dll"
}
# RXSTG.DLL: compound files (Wine's OLE32 and COML2, the storage part alone) beside the system's own OLE32, for files that one
# refuses as too new: sectors of 4096 bytes, which OLE32 before Windows 2000 does not know (src/shim/shimapi58.c)
mkstg() {
    local d="$B/rxstg" f="$FL -DWINOLE32API= -DWDLL=\"rxstg\"" s o O=""
    mkdir -p "$d"
    "$T-widl" --win32 -Oicf -h -I "$W/dlls/ole32" -I "$GEN" -I "$W/include" -o "$d/dcom.h" "$W/dlls/ole32/dcom.idl"
    for s in ole32/storage32 ole32/filelockbytes ole32/stg_stream coml2/storage32 coml2/stg_prop coml2/memlockbytes ole32/stg_prop ole32/dictionary; do
        [ -f "$W/dlls/$s.c" ] || continue
        o="$d/$(echo $s | tr / _)"; sed '/DebugInfo->Spare\[0\] *=/d' "$W/dlls/$s.c" > "$o.c"; O="$O $o.o"
        compile $f -I"$W/dlls/$(dirname $s)" -I"$d" -I"$W/dlls/ole32" -I"$G" $WINC -o "$o.o" "$o.c"
    done
    compile $f $WINC -o "$d/own.o" "$G/rxstg.c"; compile $f $WINC -o "$d/wdbg.o" "$G/wdbg.c"
    for s in exception setjmp; do compile $f $WINC -o "$d/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    printf 'LIBRARY RXSTG.DLL\nEXPORTS\n' > "$d/rxstg.def"
    "$T-nm" $O | sed -n 's/^.* T _\(Stg[A-Za-z]*\)\(@[0-9]*\)$/\1 = \1\2/p' | sort -u >> "$d/rxstg.def"
    "$T-gcc" -shared -nostdlib -o "$OUT/rxstg.dll" $O "$d/own.o" "$d/wdbg.o" "$d/we_exception.o" "$d/we_setjmp.o" "$d/rxstg.def" \
        -Wl,-e,_wine_entry@12 -Wl,--gc-sections -Wl,--enable-stdcall-fixup -Wl,-Map,"$d/rxstg.map" -s -lole32 -loleaut32 -luuid -luser32 -ladvapi32 -lkernel32 -lntdll "$CRT" -lgcc
    ls -l "$OUT/rxstg.dll"
}
# RXSHVIEW.DLL: the view of a folder, its menus and the ExplorerBrowser control out of Wine's SHELL32, over the folders of the
# system or of REXSHIM (src/wine/rxshview.c)
mkshview() {
    local d="$B/rxshview" p="$W/dlls/shell32" f="$FL -DWDLL=\"rxshview\"" s O=""
    [ -s "$p/shlview.c" ] && [ -s "$W/dlls/explorerframe/nstc.c" ] || tar -C "$(cd "$W" && pwd -P)" --strip-components=1 -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/dlls/shell32" "wine-$WV/dlls/explorerframe"
    mkdir -p "$d"; sed '/DebugInfo->Spare\[0\] *=/d' "$W/dlls/explorerframe/nstc.c" > "$d/nstc.c"
    for s in ebrowser shlview shlview_cmenu dataobject enumfmt; do [ ! -f "$p/$s.c" ] || sed '/DebugInfo->Spare\[0\] *=/d' "$p/$s.c" > "$d/$s.c"; done
    (cd "$d" && patch -s -p1 < "$G/rxshview.patch")
    for s in ebrowser shlview shlview_cmenu dataobject nstc; do compile $f -Dexplorerframe_hinstance=shell32_hInstance -I"$W/dlls/explorerframe" -I"$p" -I"$G" $WINC -o "$d/$s.o" "$d/$s.c"; O="$O $d/$s.o"; done
    compile $f -I"$p" -I"$G" $WINC -o "$d/own.o" "$G/rxshview.c"; compile $f $WINC -o "$d/wdbg.o" "$G/wdbg.c"
    for s in exception setjmp; do compile $f $WINC -o "$d/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    # the menus, words and dialogs of the view alone
    { sed -n '1,/^LANGUAGE LANG_ENGLISH/p' "$p/shell32.rc"
      sed -n '/^MENU_001 MENU/,/^MENU_RECYCLEBIN MENU/p' "$p/shell32.rc" | sed '$d' | sed '/^ Recycle Bin item menu/d'
      sed -n '/^MENU_SHV_FILE MENU/,/^END/p; /^STRINGTABLE/,/^}/p; /^IDD_FOLDER_PROPERTIES DIALOG/,/^END/p; /^IDD_FILE_PROPERTIES DIALOG/,/^END/p; /^shv_accel /,/^END/p' "$p/shell32.rc"; } | sed 's/"#msgctxt#[^#"]*#/"/; /^#pragma/d' > "$d/view.rc"
    cp "$G/rxshview.rgs" "$d/"; echo '1 WINE_REGISTRY rxshview.rgs' >> "$d/view.rc"
    (cd "$d" && "$T-windres" --preprocessor-arg=-w -I "$p" -I "$GEN" -I "$W/include" -O coff -o "$d/res.o" view.rc)
    printf 'LIBRARY RXSHVIEW.DLL\nEXPORTS\nDllGetClassObject=DllGetClassObject@12\nDllCanUnloadNow=DllCanUnloadNow@0\nRexFolderView=RexFolderView@12\nRexBackgroundMenu=RexBackgroundMenu@16\nRexItemMenu=RexItemMenu@24\nRexDataObject=RexDataObject@20\n' > "$d/rxshview.def"
    "$T-gcc" -shared -nostdlib -o "$OUT/rxshview.dll" $O "$d/own.o" "$d/wdbg.o" "$d/we_exception.o" "$d/we_setjmp.o" "$d/res.o" "$d/rxshview.def" \
        -Wl,-e,_wine_entry@12 -Wl,--gc-sections -Wl,--enable-stdcall-fixup -Wl,-Map,"$d/rxshview.map" -s -lole32 -loleaut32 -luuid -lshlwapi -lshell32 -lcomctl32 -luxtheme -lversion -lgdi32 -luser32 -ladvapi32 -lkernel32 -lntdll "$CRT" -lgcc
    ls -l "$OUT/rxshview.dll"
}
# prog_NAME: a program of the command line (Wine's programs/NAME): runtime/cmd/x86, CMD.EXE as RXCMD.EXE
mkprog() {
    local n="$1" d="$B/prog_$1" o="${OUTCMD:-$HERE/runtime/cmd/x86}" f="$FL -DWDLL=\"$1\"" s O="" L x
    [ -s "$SRC/programs/wine-$WV/programs/$n/Makefile.in" ] || { mkdir -p "$SRC/programs"; tar -C "$SRC/programs" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/programs/$n"; }
    mkdir -p "$d" "$o"; [ ! -d "$d/s" ] || find "$d/s" -type f -delete
    mkdir -p "$d/s"; find "$SRC/programs/wine-$WV/programs/$n" -maxdepth 1 -type f -exec cp {} "$d/s/" \;
    sed -i '/DebugInfo->Spare\[0\] *=/d' "$d/s"/*.c
    [ ! -f "$G/prog_$n.patch" ] || (cd "$d/s" && patch -s -p1 < "$G/prog_$n.patch")
    for s in "$d/s"/*.c "$G/prog_${n}"_*.c; do [ -f "$s" ] || continue; x="$d/$(basename "$s" .c).o"; compile $f -include "$G/wprog.h" -I"$d/s" $WINC -o "$x" "$s"; O="$O $x"; done
    for s in "$d/s"/*.rc; do [ -f "$s" ] || continue; x="$d/$(basename "$s" .rc).res.o"; (cd "$d/s" && "$T-windres" --preprocessor-arg=-w -I . -I "$GEN" -I "$W/include" -O coff -o "$x" "$s"); O="$O $x"; done
    compile $f $WINC -o "$d/wdbg.o" "$G/wdbg.c"; compile $f $WINC -o "$d/wprog.o" "$G/wprog.c"; "$T-gcc" -c $CPU -O2 -Wall -fno-builtin -o "$d/wcrt.o" "$G/wcrt.c"
    for s in exception setjmp; do compile $f $WINC -o "$d/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    "$T-ar" rc "$d/libwx.a" "$d"/we_*.o "$d/wcrt.o"
    L="$(sed -n 's/^\(DELAY\)\{0,1\}IMPORTS *= *//p' "$d/s/Makefile.in" | tr ' ' '\n' | grep -v '^$\|^kernelbase$\|^msvcrt\|^ntdll$' | sed 's/^/-l/' | tr '\n' ' ')"
    x="$n"; [ "$n" != cmd ] || x=rxcmd
    "$T-gcc" -nostdlib -mconsole -o "$o/$x.exe" $O "$d/wprog.o" "$d/wdbg.o" -Wl,--start-group "$d/libwx.a" $L -Wl,--end-group -luser32 -ladvapi32 -lkernel32 -lntdll "$CRT" $MUSL "$CRT" -lgcc \
        -Wl,-e,_prog_entry -Wl,--subsystem,console:3.10 -Wl,--gc-sections -Wl,--enable-stdcall-fixup -Wl,-Map,"$d/$n.map" -s
    ls -l "$o/$x.exe"
}
# a type library by itself (dlls/mshtml.tlb)
mktlb() {
    local n="${1%.tlb}"
    [ -d "$W/dlls/$1" ] || tar -C "$SRC" -xJf "$SRC/wine-$WV.tar.xz" "wine-$WV/dlls/$1"
    "$T-widl" --win32 --nostdinc -t -I "$GEN" -I "$W/include" -L "$HERE/runtime/rosrt" -o "$OUT/$1" "$W/dlls/$1/${n}_tlb.idl"
    ls -l "$OUT/$1"
}
for M in "$@"; do
    P="$B/$M"; O="$B/$M.obj${RN_TRACE:+t}"
    echo "[*] $M"
    if [ "$M" = rexnls ]; then mknls; continue; fi
    if [ "$M" = rxrpcss ]; then mkrpcss; continue; fi
    if [ "$M" = rxstg ]; then mkstg; continue; fi
    if [ "$M" = rxshview ]; then mkshview; continue; fi
    case "$M" in *.tlb) mktlb "$M"; continue;; prog_*) mkprog "${M#prog_}"; continue;; esac
    if [ ! -f "$P/.done" ] || { [ -f "$G/$M.patch" ] && [ "$G/$M.patch" -nt "$P/.done" ]; }; then
        N="$P.new"; [ ! -d "$N" ] || find "$N" -type f -delete
        mkdir -p "$N"
        PS="$(sed -n 's/^PARENTSRC *= *//p' "$W/dlls/$M/Makefile.in")"      # (one source for many versions: D3DX9_24 to 43, XAUDIO2_0 to 7)
        [ -z "$PS" ] || (cd "$W/dlls/$M/$PS" && find . -maxdepth 1 -type f ! -name Makefile.in ! -name '*.spec' -exec cp {} "$N/" \;)
        cp -r "$W/dlls/$M/." "$N/"
        sed -i '/DebugInfo->Spare\[0\] *=/d' "$N"/*.c
        for s in "$N"/*.rc; do [ ! -f "$s" ] || sed -i 's/"#msgctxt#[^#"]*#/"/' "$s"; done        # (hints for translators, which Wine's own resource compiler takes out)
        [ ! -f "$G/$M.patch" ] || (cd "$N" && patch -s -p1 < "$G/$M.patch")
        [ "$M" != hhctrl.ocx ] || python3 -I "$HERE/tools/mkhhbmp.py" "$W/dlls" "$N" || fail "$M pictures"
        update "$N" "$P"; find "$N" -type f -delete; touch "$P/.done"
    fi
    mkdir -p "$O"; OBJS=""; case "$M" in *.ocx) DLL="$M";; *) DLL="$M.dll";; esac
    # (DELAYIMPORTS: src/wine/<module>_late.c finds those functions at the first call)
    LIBS="$(sed -n 's/^IMPORTS *= *//p' "$P/Makefile.in" | tr ' ' '\n' | grep -v '^$\|\$' | grep -v "^uuid$\|^ucrtbase\|^msvcrt\|^ntdll$\|^kernelbase$" | sed 's/^/-l/' | tr '\n' ' ')"
    for s in $LIBS; do s="${s#-l}"; [ "$s" = uuid ] || wlib "$s" || true; done
    # (a module built here before: its import library from its own list of functions - RTWORKQ for MFPLAT, MFPLAT for MF)
    for s in $LIBS; do s="${s#-l}"; [ ! -s "$B/$s.obj/$s.dll" ] || [ "$LIBD/lib$s.a" -nt "$B/$s.obj/$s.def" ] || python3 -I "$HERE/tools/implib.py" "$B/$s.obj/$s.def" "$LIBD/lib$s.a" "$T-dlltool"; done
    CF="$FL $(sed -n 's/^EXTRADEFS *= *//p' "$P/Makefile.in")"; CLIB="$CRT $MUSL $CRT"; PROXY=""; XL=""; LATE=""
    for n in $(grep -o '\$([A-Z0-9]*_PE_LIBS)' "$P/Makefile.in" | sed 's/^\$(//; s/_PE_LIBS)$//' | tr A-Z a-z | sort -u); do
        case "$n" in musl|tiff|jpeg|png) continue;; esac              # (the picture libraries need each other: plib)
        mklib "$n"; XL="$XL $B/lib_$n.a"; CF="$CF $(libcf "$n")"
    done
    unset SPEC_IMPORT
    case "$M" in
    uxtheme)  LIBS="-lmsimg32 $LIBS"; OWNLIB="";;                 # (its hooks into Wine's USER32: src/wine/uxtheme_late.c)
    msvcrt)   CF="$FL -fno-builtin"; CLIB="$MUSL"; OWNLIB="$MUSL";;
    riched32) ilib riched20; OWNLIB="";;                         # (the window procedure is RICHED20.DLL's)
    riched20) LIBS="-lusp10 $LIBS"; OWNLIB="$O/we_uuid.o";;       # (Wine's GDI32 has Uniscribe's functions)
    mlang)    LIBS="-loleaut32 $LIBS"; OWNLIB="";;
    dbghelp)  LIBS="-lversion $LIBS"; OWNLIB="";;              # (Wine's KERNELBASE has VERSION.DLL's)
    imagehlp) LIBS="-ldbghelp $LIBS"; OWNLIB=""; export SPEC_IMPORT=DBGHELP;;   # (loaded at the first call in Wine)
    windowscodecs) plib tiff jpeg png zlib; CF="$FL $PINC"; LIBS="-lwtiff -lwjpeg -lwpng -lwzlib $(echo "$LIBS" | sed 's/-lwindowscodecs\b//')"; OWNLIB="";;
    comctl32_v6) sed -n 's/^.*const *[A-Za-z]* *\(UIA_[A-Za-z0-9_]*\) *= *\([0-9]*\) *;.*$/#define \1 \2/p' "$W/include/uiautomationclient.idl" > "$P/uia_ids.h"; CF="$CF -include $P/uia_ids.h"
              LIBS="-lusp10 -lshlwapi $LIBS"; OWNLIB="";;
    oleaut32) OWNLIB=""; export SPEC_IMPORT=OLE32;;             # (the error objects)
    ole32)    LIBS="$(echo "$LIBS" | sed 's/-lcombase\b//; s/-lcoml2\b//')"; OWNLIB=""; export SPEC_LOCAL="combase coml2"
              CF="$CF -DDllMain=ole32_DllMain -DDllGetClassObject=ole32_DllGetClassObject";;
    combase)  CF="$CF -DDllMain=combase_DllMain -DDllGetClassObject=combase_DllGetClassObject -DhProxyDll=combase_hProxyDll -DIID_IRemUnknown=combase_IID_IRemUnknown -DMIDL_user_allocate=combase_midl_alloc -DMIDL_user_free=combase_midl_free"; OWNLIB="";;
    msi)      ilib mspatcha; OWNLIB="";;
    mshtml)   LIBS="$LIBS -lwininet"; OWNLIB="";;                  # (WININET at the first call in Wine; INETCOMM is not wanted, src/wine/mshtml_late.c)
    uiautomationcore)                                          # (the numbers stand in a module of the IDL, which an older widl leaves out of the header)
              sed -n 's/^.*const *[A-Za-z]* *\(UIA_[A-Za-z0-9_]*\) *= *\([0-9]*\) *;.*$/#define \1 \2/p' "$W/include/uiautomationclient.idl" > "$P/uia_ids.h"; CF="$CF -include $P/uia_ids.h"; OWNLIB="";;
    xaudio2_*|xactengine*|xapofx*|x3daudio*)                   # (FAudio, libs/faudio: what it wants of Media Foundation at the first use)
              wlib mfuuid; LATE=1; LIBS="$LIBS -lmfuuid"; OWNLIB="";;
    d3dx9_*)  LIBS="-lusp10 $LIBS"; OWNLIB="";;                 # (Wine's GDI32 has Uniscribe's functions)
    d3dcompiler_*)                                             # (Wine's WINED3D has the compiler, libs/vkd3d, for all of them)
              mklib vkd3d; XL="$XL $B/lib_vkd3d.a"; CF="$CF $(libcf vkd3d)"; LIBS=""; OWNLIB="$B/lib_vkd3d.a";;
    msacm32)  wlib gsm; LIBS="$LIBS -lgsm"; OWNLIB="";;         # (msacm32_gsm.c)
    *)        OWNLIB="";;
    esac
    if [ "$(cat "$O/.opt" 2>/dev/null)" != "$CF" ]; then find "$O" -name '*.o' -delete; printf '%s' "$CF" > "$O/.opt"; fi       # other options: everything anew
    [ -z "$LATE" ] || compile $FL $WINC -o "$O/we_mf.o" "$G/faudio_late.c"
    SRCS="$(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\.\(c\|rc\|idl\|y\|l\)\b')"
    WL="$T-widl --win32 --nostdinc $(sed -n 's/^EXTRADEFS *= *//p' "$P/Makefile.in" | tr ' ' '\n' | grep '^-D' | tr '\n' ' ') $(sed -n 's/^EXTRAIDLFLAGS *= *//p' "$P/Makefile.in") -I $P -I $GEN -I $W/include -L $HERE/runtime/rosrt"
    case "$M" in rpcrt4|ole32|combase) WL="$WL -Oicf";; esac        # (stubs for the interpreter, as Wine's own build makes them: RPCRT4 takes its tables from such a one)
    for s in $SRCS; do                                               # headers of its own first
        case "$s" in
        *.idl) ! { grep -q "pragma makedep .*\(header\|proxy\|typelib\)\b" "$P/$s" || grep -qs "include \"$(basename "$s" .idl)\.h\"" "$P"/*.c "$P"/*.h; } || $WL -h -o "$P/$(basename "$s" .idl).h" "$P/$s";;
        *.y)   [ "$P/${s%.y}.tab.c" -nt "$P/$s" ] || bison -Wno-other --defines="$P/${s%.y}.tab.h" -o "$P/${s%.y}.tab.c" "$P/$s";;                  # (a parser: SQL, conditions)
        esac
    done
    for s in $SRCS; do
        ! grep -qx "$s" "$G/$M.skip" 2>/dev/null || continue             # not wanted here (src/wine/<module>.skip)
        [ "$M/$s" = windowscodecs/uuid.c ] || ! grep -q "pragma makedep implib" "$P/$s" || continue        # for Wine's import library only
        o="$O/$(basename "${s%.*}")"
        case "$s" in
        *.c)  o="$o.o"
              [ -f "$o" ] && [ "$o" -nt "$P/$s" ] && [ "$o" -nt "$P/.hdr" ] || compile $CF -DWDLL="\"$M\"" -I"$P" -I"$G" $WINC -o "$o" "$P/$s";;
        *.l)  o="$o.yy.o"                                             # (its scanner)
              [ "$P/${s%.l}.yy.c" -nt "$P/$s" ] || flex -o "$P/${s%.l}.yy.c" "$P/$s"
              [ -f "$o" ] && [ "$o" -nt "$P/${s%.l}.yy.c" ] || compile $CF -DWDLL="\"$M\"" -I"$P" -I"$G" $WINC -o "$o" "$P/${s%.l}.yy.c";;
        *.y)  o="$o.tab.o"
              [ -f "$o" ] && [ "$o" -nt "$P/$s" ] || compile $CF -DWDLL="\"$M\"" -I"$P" -I"$G" $WINC -o "$o" "$P/${s%.y}.tab.c";;
        *.rc) o="$o.res.o"
              (cd "$P" && "$T-windres" --preprocessor-arg=-w -I . -I "$G" -I "$GEN" -I "$W/include" -O coff -o "$o" "$s");;
        *.idl)                                                       # COM: registration scripts, type libraries, proxies
              i="$o"; o=""
              for k in "register _r" "regtypelib _t" "typelib _l"; do
                  set -- $k
                  grep -q "pragma makedep .*\b$1\b" "$P/$s" || continue
                  $WL -o "$i$2.res" "$P/$s"
                  "$T-windres" -J res -O coff -i "$i$2.res" -o "$i$2.res.o"; o="$o $i$2.res.o"
              done
              for k in "client -c _c" "server -s _s"; do                 # remote procedure calls of its own
                  set -- $k
                  grep -q "pragma makedep .*\b$1\b" "$P/$s" || continue
                  [ "$i$3.c" -nt "$P/$s" ] || $WL $2 -o "$i$3.c" "$P/$s"
                  [ "$i$3.o" -nt "$i$3.c" ] || compile $CF -DEH_UNWINDING=2 -DEH_EXIT_UNWIND=4 -DEH_NESTED_CALL=16 -I"$P" $WINC -o "$i$3.o" "$i$3.c"
                  o="$o $i$3.o"
              done
              if grep -q "pragma makedep .*\bproxy\b" "$P/$s"; then
                  [ "${i}_p.c" -nt "$P/$s" ] || $WL -p -o "${i}_p.c" "$P/$s"
                  [ "${i}_p.o" -nt "${i}_p.c" ] || compile $CF -DEH_UNWINDING=2 -DEH_EXIT_UNWIND=4 -DEH_NESTED_CALL=16 -I"$P" $WINC -o "${i}_p.o" "${i}_p.c"      # (names of an older Wine)
                  o="$o ${i}_p.o"; PROXY="$PROXY $(basename "$i")"
              fi;;
        esac
        OBJS="$OBJS $o"
    done
    if [ -n "$PROXY" ]; then
        "$T-widl" --dlldata-only -o "$O/dlldata.c" $PROXY
        compile $CF -UDllGetClassObject -UDllMain $(sed -n 's/^dlldata_EXTRADEFS *= *//p' "$P/Makefile.in") -I"$P" $WINC -o "$O/dlldata.o" "$O/dlldata.c"; OBJS="$OBJS $O/dlldata.o"
    fi
    for s in "$G/${M}"_*.c; do                                       # ours: delay-loaded functions and additions
        [ -f "$s" ] || continue
        o="$O/x$(basename "${s%.c}").o"; OBJS="$OBJS $o"
        [ -n "$(find "$o" -newer "$s" -newer "$HERE/src/dx/dxscreen.c" -newer "$HERE/src/dx/dxfmt.c" 2>/dev/null)" ] || compile $FL $WINC -I"$P" -I"$HERE/src/common" -I"$W/dlls" -I"$W/libs/gsm/inc" -o "$o" "$s"
    done
    compile $FL -DWDLL="\"$M\"" $WINC -o "$O/wdbg.o" "$G/wdbg.c"
    for s in exception setjmp dll_canunload dll_main dll_register; do [ -s "$O/we_$s.o" ] || compile $FL $WINC -o "$O/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
    "$T-gcc" -c $CPU -O2 -Wall -o "$O/we_wreg.o" "$G/wreg.c"         # registration from the DLL's own scripts
    "$T-gcc" -c $CPU -O2 -Wall -fno-builtin -o "$O/we_wcrt.o" "$G/wcrt.c"     # what MSVCRT.DLL has not
    [ -s "$O/we_uuid.o" ] || "$T-gcc" -c $CPU -O2 -w $DEFS $WINC -o "$O/we_uuid.o" "$W/libs/uuid/uuid.c"
    "$T-ar" rc "$O/libwx.a" "$O"/we_*.o
    if grep -q "DllCanUnloadNow" "$P/$M.spec" && ! "$T-nm" $OBJS 2>/dev/null | grep -q " T _DllCanUnloadNow"; then OBJS="$OBJS $O/we_dll_canunload.o"; fi
    if grep -q "DllRegisterServer" "$P/$M.spec" && grep -qi "makedep .*register\|WINE_REGISTRY" "$P"/*.idl "$P"/*.rc 2>/dev/null && ! "$T-nm" $OBJS 2>/dev/null | grep -q " T _DllRegisterServer"; then OBJS="$OBJS $O/we_dll_register.o"; fi
    [ -z "${OBJONLY:-}" ] || continue
    # OLE32.DLL of Windows up to 7 is one DLL; Wine 11 has it in three, and Windows NT 3.1 follows no forwarders
    if [ "$M" = ole32 ]; then
        for s in combase coml2; do
            OBJONLY=1 bash "$0" "$s"
            for o in $(find "$B/$s.obj${RN_TRACE:+t}" -name '*.o' ! -name 'wdbg.o' ! -name 'we_*'); do OBJS="$OBJS $o"; done
        done
    fi
    python3 -I "$HERE/tools/spec2def.py" "$P/$M.spec" "$(echo "$DLL" | tr a-z A-Z)" "$T-nm" "$O/$M.def" $(echo "$OBJS" | tr ' ' '\n' | grep -v '\.res\.o$') $OWNLIB
    "$T-gcc" -shared -nostdlib -o "$O/$DLL" $OBJS "$O/wdbg.o" "$O/$M.def" -L"$LIBD" -Wl,--start-group "$O/libwx.a" $LIBS $XL -Wl,--end-group -luuid -luser32 -ladvapi32 -lkernel32 -lntdll $CLIB -lgcc \
        -Wl,-e,_wine_entry@12 -Wl,--enable-stdcall-fixup -Wl,--exclude-all-symbols -Wl,--gc-sections -Wl,-Map,"$O/$M.map" -s
    cp "$O/$DLL" "$OUT/$DLL"
    ls -l "$OUT/$DLL"
done
