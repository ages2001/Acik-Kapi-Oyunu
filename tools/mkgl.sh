#!/usr/bin/env bash
# mkgl.sh - build OPENGL32.DLL, the software OpenGL for Windows versions that
# have none (NT 3.1, NT 3.5, Windows 95 before OSR 2)
# by ages2001
#
#   tools/mkgl.sh [OUT_DIR]          (default: runtime/opengl)
#
# It is Mesa's software rasteriser (MIT licence): OpenGL 2.1 with GLSL 1.20,
# drawn by the processor into memory that SwapBuffers puts on the screen.
# Mesa 8.0.5 is the last release whose archive holds nearly all generated
# files, so that a compiler is all it needs.  Mesa's own Windows driver is not
# used: since 8.0 it draws nothing any more (its buffers have no memory the
# rasteriser could map; the same in 9.2.5, the last release that has it).
#
#   src/opengl/rexwgl.c           the Windows side: contexts, pixel formats, the
#                                 pictures of the windows (instead of Mesa's own)
#   src/dx/dxscreen.c, dxfmt.c    a finished picture to the screen, shared with
#                                 REXDX.DLL ($REX_DX_SRC, default src/dx)
#   src/opengl/pyfix.py           Mesa's Python 2 generator scripts for Python 3
#
# Needs: mingw-w64 (i686 gcc/g++), a host gcc/g++ (Mesa's shader compiler
# makes the table of GLSL functions while it is built), python3, curl, tar, patch.
# The source is downloaded once into $REX_GL_SRC (default build/glsrc).
#
# Result: OUT_DIR/OPENGL32.DLL, MESA.TXT (licence) and SOURCES.TXT.
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$HERE/runtime/opengl}"
SRC="${REX_GL_SRC:-$HERE/build/glsrc}"
V="${MESA_VERSION:-8.0.5}"
G="$HERE/src/opengl"
T=i686-w64-mingw32
CPU="${REX_GL_CPU:--march=i586 -mtune=generic}"
mkdir -p "$SRC" "$OUT"
M="$SRC/Mesa-$V"
if [ ! -d "$M/src/mesa" ]; then
    echo "[*] Mesa $V source"
    [ -s "$SRC/MesaLib-$V.tar.bz2" ] || curl -fsSL -m 900 -o "$SRC/MesaLib-$V.tar.bz2" "https://archive.mesa3d.org/older-versions/${V%%.*}.x/$V/MesaLib-$V.tar.bz2"
    tar -C "$SRC" -xjf "$SRC/MesaLib-$V.tar.bz2"
fi
B="$SRC/build"; W="$B/src"
rm -rf "$W"; mkdir -p "$B/o" "$B/host" "$W"
cp -rp "$M/include" "$M/src" "$W/"
cd "$W/src"
lst() {      # lst FILE VARIABLE : a list out of one of Mesa's makefiles
    python3 -I - "$1" "$2" <<'P'
import re, sys
t = open(sys.argv[1]).read().replace('\\\n', ' ')
v = {m[0]: m[1] for m in re.findall(r'^([A-Z0-9_-]+)\s*:?=\s*(.*)$', t, re.M)}
def ex(s): return re.sub(r'\$\(([A-Z0-9_-]+)\)', lambda m: ex(v.get(m[1], '')), s)
print(' '.join(x for x in ex(v[sys.argv[2]]).split() if not x.startswith('#')))
P
}
J=$(( $(getconf _NPROCESSORS_ONLN) / 2 )); [ "$J" -gt 0 ] || J=1; [ -z "${REX_GL_J:-}" ] || J=$REX_GL_J
cc() {       # cc OUTDIR COMPILER FLAGS -- FILES : what is not newer than its object
    local o="$1" c="$2" f=(); shift 2
    while [ "$1" != "--" ]; do f+=("$1"); shift; done; shift
    mkdir -p "$o"
    printf '%s\n' "$@" | xargs -P "$J" -I{} bash -c 'o="$1/$(echo "$2" | tr /. __).o"; shift; s="$1"; shift; [ "$o" -nt "$s" ] && [ "$s" != glsl/builtin_function.cpp ] || "$@" -c -o "$o" "$s" 2>"$o.log" || { echo "FAILED $s"; head -30 "$o.log"; exit 255; }' _ "$o" {} "$c" "${f[@]}"
}
# ---- the GLSL compiler for the build machine makes builtin_function.cpp
GI="-I. -Iglsl -Iglsl/glcpp -Imesa -Imapi -I../include -Imesa/program"
GLC=$(for f in $(lst glsl/Makefile.sources LIBGLSL_CXX_SOURCES) glsl_lexer.cpp glsl_parser.cpp; do echo glsl/$f; done)
GCC=$(for f in $(lst glsl/Makefile.sources LIBGLSL_SOURCES) glcpp/pp.c glcpp/glcpp-lex.c glcpp/glcpp-parse.c; do echo glsl/$f; done)
if [ ! -s "$B/builtin_function.cpp" ]; then
    echo "[*] GLSL functions"
    cc "$B/host" g++ -O1 -w -std=gnu++98 -fpermissive -DHAVE_PTHREAD -DPTHREADS $GI -- $GLC glsl/builtin_stubs.cpp glsl/standalone_scaffolding.cpp glsl/main.cpp
    cc "$B/host" gcc -O1 -w -std=gnu89 -D_GNU_SOURCE -DHAVE_PTHREAD -DPTHREADS $GI -- $GCC mesa/program/hash_table.c mesa/program/symbol_table.c
    g++ -o "$B/builtin_compiler" "$B"/host/*.o -lpthread
    python3 -I "$G/pyfix.py" glsl/builtins/tools/*.py
    (cd glsl/builtins/tools && python3 generate_builtins.py "$B/builtin_compiler") > "$B/builtin_function.cpp"
    grep -c '#error' "$B/builtin_function.cpp" | grep -q '^0$' || { echo "builtin_function.cpp has errors"; exit 1; }
fi
cp "$B/builtin_function.cpp" glsl/builtin_function.cpp
echo '/* a release, not a git checkout */' > mesa/main/git_sha1.h
# ---- the DLL
DEF="-DWIN32 -D_WIN32 -D_WIN32_WINNT=0x0400 -DWINVER=0x0400 -DNDEBUG -DWIN32_THREADS -D__GDI32__ -D_GDI32_ -DBUILD_GL32 -D_GLAPI_NO_EXPORTS -DMAPI_MODE_UTIL -DFEATURE_GL=1 -D__STDC_CONSTANT_MACROS"
FL="-O2 $CPU -w -fno-strict-aliasing -fno-math-errno -fno-trapping-math -fno-ident -fno-asynchronous-unwind-tables -mno-ms-bitfields"
DX="${REX_DX_SRC:-$HERE/src/dx}"
INC="-I. -Imapi -Imapi/glapi -Imesa -Imesa/main -Iglsl -Iglsl/glcpp -I../include -I$G -I$DX -I$HERE/src/common"
MC=$(for f in $(lst mesa/sources.mak MESA_SOURCES); do echo mesa/$f; done | grep -v "x86-64\|sparc\|ppc")
MX=$(for f in $(lst mesa/sources.mak MESA_CXX_SOURCES); do echo mesa/$f; done)
echo "[*] Mesa: $(echo $MC $MX $GLC $GCC | wc -w) files"
cc "$B/o" $T-gcc $FL -std=gnu99 $DEF $INC -- $MC $GCC mapi/glapi/glapi_dispatch.c mapi/glapi/glapi_entrypoint.c mapi/glapi/glapi_getproc.c mapi/glapi/glapi_nop.c mapi/glapi/glthread.c mapi/glapi/glapi.c mapi/mapi/u_current.c mapi/mapi/u_execmem.c mapi/mapi/u_thread.c
for f in "$G/rexwgl.c" "$DX/dxscreen.c" "$DX/dxfmt.c"; do $T-gcc $FL -Wall -Wno-unused -std=gnu99 $DEF $INC -c -o "$B/o/rex_$(basename "$f" .c).o" "$f"; done
cc "$B/o" $T-g++ $FL -std=gnu++98 -fpermissive -fno-exceptions -fno-rtti -fno-threadsafe-statics $DEF $INC -- $MX $GLC glsl/builtin_function.cpp
$T-g++ $FL -fno-exceptions -fno-rtti -c -o "$B/o/rex_cxx.o" "$G/rexcxx.cpp"
echo "[*] link"
{ echo "LIBRARY OPENGL32.DLL"; echo "EXPORTS"; grep -o '^	gl[A-Z][A-Za-z0-9]*' mesa/drivers/windows/gdi/mesa.def
  sed -n 's/^WGL .*WINAPI \(wgl[A-Za-z]*\)(.*/	\1/p' "$G/rexwgl.c" | sort -u; } > "$B/opengl32.def"
$T-gcc -shared -static-libgcc -Wl,--subsystem,windows:3.10 -Wl,--major-os-version,3 -Wl,--minor-os-version,10 -Wl,--enable-stdcall-fixup -Wl,--disable-auto-import -Wl,--gc-sections -s \
    -o "$OUT/OPENGL32.DLL" "$B"/o/*.o "$B/opengl32.def" -lgdi32 -luser32 -lkernel32
ls -la "$OUT/OPENGL32.DLL"
