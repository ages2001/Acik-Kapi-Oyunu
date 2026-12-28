#!/usr/bin/env bash
# mkcrt64.sh OUT [NAME VER]... - REX64: C runtime DLLs for x64 programs (SYSTEM64\MSVCRT.DLL, UCRTBASE.DLL, VCRT140.DLL)
# by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
# From the sources of Wine 11.0 (LGPL 2.1 or later), unchanged; they import only REX64's own KERNEL32 and NTDLL (build64.sh first).
set -eu
HERE="$(cd "$(dirname "$0")/.." && pwd)"; SRC="${REX_WINE_SRC:-$HERE/build/winesrc}"; W="$SRC/wine-11.0"; T="${REX_MINGW64:-x86_64-w64-mingw32}"; O="$HERE/build/obj/rex64"; B="$O/crt"; OUT="$1"; shift
[ $# -gt 0 ] || set -- msvcrt 0 ucrtbase 140 vcruntime140 14
GEN="$SRC/build/gen"; INC="-I$GEN -I$W/include -I$W/include/msvcrt"
FL="-O2 -w -fno-builtin -ffunction-sections -fno-strict-aliasing -fno-stack-protector -D__WINESRC__ -D__WINE_PE_BUILD -DDECLSPEC_IMPORT= -D_ACRTIMP= -D_CRTIMP= -DWINE_NO_TRACE_MSGS"
mkdir -p "$B/musl"
if [ ! -s "$B/libmusl.a" ]; then
    for s in "$W"/libs/musl/src/math/*.c; do nice "$T-gcc" -c $FL -D_UCRT -I"$W/libs/musl/src/internal" -I"$W/include/msvcrt" -I"$W/include" -o "$B/musl/$(basename "$s" .c).o" "$s" || echo "  (musl: $(basename "$s") left out)"; done
    "$T-ar" rc "$B/libmusl.a" "$B"/musl/*.o
fi
for s in exception setjmp; do "$T-gcc" -c $FL $INC -o "$B/we_$s.o" "$W/dlls/winecrt0/$s.c"; done
"$T-gcc" -c -O2 -w -o "$B/dbg.o" "$HERE/src/rex64/crt/dbg.c"
while [ $# -gt 1 ]; do
    N=$1; V=$2; shift 2; D="$B/$N"; mkdir -p "$D"; S="$W/dlls/msvcrt"; SPEC="$W/dlls/$N/$N.spec"; MV=$V; UC=""
    [ "$N" != ucrtbase ] || { UC="-D_UCRT"; "$T-gcc" -c -O2 -w -o "$D/ucrt.o" "$HERE/src/rex64/crt/ucrt.c"; }
    [ "$N" != vcruntime140 ] || { MV=140; UC="-D_UCRT"; }
    if [ "$N" = vcruntime140 ]; then touch "$D/.done"; rm -f "$D/empty.o"; "$T-gcc" -c -O2 -o "$D/vcrt.o" "$HERE/src/rex64/crt/vcrt.c"; printf 'LIBRARY UCRTBASE.DLL\nEXPORTS\n__processing_throw\n' > "$D/u.d"; "$T-dlltool" -d "$D/u.d" -l "$D/u.a"; fi      # (nearly all of it is in UCRTBASE.DLL: forwards)
    if [ ! -f "$D/.done" ]; then
        for f in "$S"/*.c; do b="$(basename "$f" .c)"; case "$b" in except_i386|except_arm*|crt_*|onexit|iob) continue;; esac; nice "$T-gcc" -c $FL $UC -D_MSVCR_VER=$MV $INC -I"$S" -o "$D/$b.o" "$f" || exit 1; done; touch "$D/.done"
    fi
    python3 -I - "$SPEC" "$D/x.def" "$(echo "$N" | tr a-z A-Z).DLL" $("$T-nm" "$D"/*.o "$B"/*.o "$B/libmusl.a" 2>/dev/null | sed -n 's/^.* [TDBRC] //p' | sort -u) <<'PY'
import re, sys
have = set(sys.argv[4:]); o = ['LIBRARY "%s"' % sys.argv[3], 'EXPORTS']; no = []
for l in open(sys.argv[1], encoding='latin1'):
    m = re.match(r'\s*(@|\d+)\s+(stdcall|cdecl|thiscall|varargs|stub|extern|fastcall)\s+((?:-\S+\s+)*)([\w@$?.]+)\s*(?:\(([^)]*)\))?\s*(\S+)?', l)
    if not m or m.group(2) == 'stub': continue
    a = re.search(r'-arch=(\S+)', m.group(3)); n, t = m.group(4), m.group(6) or m.group(4)
    if a and not a.group(1).startswith('!i386') and 'win64' not in a.group(1) and 'x86_64' not in a.group(1): continue
    if '-i386' in m.group(3): continue
    if '.' in t and not t.startswith('?'): o.append(' "%s"=%s.%s' % (n, t.split('.')[0].upper(), t.split('.')[1])); continue
    if t not in have: no.append(n); continue
    o.append(' "%s"%s%s' % (n, '="%s"' % t if t != n else '', ' DATA' if m.group(2) == 'extern' else ''))
open(sys.argv[2], 'w').write('\n'.join(o) + '\n'); print('  %s: %d functions, not there: %d %s' % (sys.argv[3], len(o) - 2, len(no), ' '.join(no[:12])))
PY
    F="$(echo "$N" | tr a-z A-Z | cut -c1-8).DLL"; [ "$N" != vcruntime140 ] || F=VCRT140.DLL
    "$T-gcc" -shared -nostdlib -s -Wl,--gc-sections -Wl,-e,DllMain -Wl,--image-base,0x$(case $N in msvcrt) echo 11000000;; ucrtbase) echo 11200000;; *) echo 11400000;; esac) -o "$OUT/$F" "$D"/*.o "$B/dbg.o" "$D/x.def" "$B/we_exception.o" "$B/we_setjmp.o" "$B/libmusl.a" "$O/libKERNEL32.a" "$O/libNTDLL.a" "$O/libUSER32.a" "$O/libADVAPI32.a" $([ ! -f "$D/u.a" ] || echo "$D/u.a") -lgcc
    ls -l "$OUT/$F"
done
