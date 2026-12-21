#!/usr/bin/env bash
# RetroExtender - cross build orchestrator
# by ages2001
#
# Produces PE binaries for every supported tier:
#   bin/nt31/  Open Watcom, subsystem 3.10  -> NT 3.1 / 3.5 / 3.51 (+ NT4/9x)
#   bin/x86/   mingw-w64 i686, subsystem 4.0 -> NT4 / 2000 / XP / Win9x
#   bin/x64/   mingw-w64 x86_64              -> XP x64 / 2003 x64
#
# Usage:  build/build.sh [clean|common|all|<component>] [--only <tier>]
set -u
HERE="$(cd "$(dirname "$0")/.." && pwd)"
cd "$HERE"
. build/rexenv.sh

OBJ="$HERE/build/obj"
GRO="$OBJ/nt31-rexgro.obj"   # Open Watcom: -sg calls __GRO, ours (src/common/rexgro.c)
# mingw i686 builds are compile checks only: they need MSVCRT.DLL, which
# Windows 95 RTM and NT 3.x lack.  The shipped x86 set is the Open Watcom one.
MGX86="$OBJ/mgx86"
BIN="$HERE/bin"
INC="-Iinclude -Isrc/common"
mkdir -p "$OBJ" "$BIN/x86" "$MGX86" "$BIN/x64"

COMMON_SRC="src/common/rexos.c src/common/rexini.c src/common/rexstr.c src/common/rexlog.c"

say()  { printf '  %-10s %-8s %s\n' "$1" "$2" "$3"; }
fail() { echo "ERROR: $*" >&2; exit 1; }

# --------------------------------------------------------------------------
# mingw helpers
# --------------------------------------------------------------------------
mg_cc() { # tier cc srcs... -> echoes objs
    local tier="$1" cc="$2"; shift 2
    local out=""
    for s in "$@"; do
        local o="$OBJ/$tier-$(basename "${s%.c}").o"
        "$cc" -c -O2 -std=gnu89 $INC "$s" -o "$o" \
            2> "$OBJ/err" || { cat "$OBJ/err"; fail "compile $s ($tier)"; }
        out="$out $o"
    done
    echo "$out"
}

# subsystem version stamp for old Windows
MG_OSVER="-Wl,--major-os-version,4 -Wl,--minor-os-version,0 -Wl,--major-subsystem-version,4 -Wl,--minor-subsystem-version,0"

# --------------------------------------------------------------------------
# Open Watcom helpers (NT 3.x)
# --------------------------------------------------------------------------
wc_cc() { # srcs... -> echoes objs
    local out=""
    for s in "$@"; do
        local o="$OBJ/nt31-$(basename "${s%.c}").obj"
        wcc386 -bt=nt -q -s -sg -w2 -oaxt $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" \
            "$s" -fo="$o" 2> "$OBJ/err" || { cat "$OBJ/err"; fail "wcc $s"; }
        out="$out $o"
    done
    echo "$out"
}

# --------------------------------------------------------------------------
# Build the common static pieces (just object lists reused by components)
# --------------------------------------------------------------------------
build_common() {
    echo "[*] common runtime"
    [ "$REX_HAVE_MINGW32" = 1 ] && { mg_cc x86 "${REX_MINGW32}-gcc" $COMMON_SRC >/dev/null; say mgx86 cc "rexcommon"; }
    [ "$REX_HAVE_MINGW64" = 1 ] && { mg_cc x64 "${REX_MINGW64}-gcc" $COMMON_SRC >/dev/null; say x64 cc "rexcommon"; }
    [ "$REX_HAVE_WATCOM"  = 1 ] && { wc_cc $COMMON_SRC >/dev/null; say x86 cc "rexcommon"; }
    # the stack prober every Open Watcom binary links (src/common/rexgro.c)
    [ "$REX_HAVE_WATCOM"  = 1 ] && { wcc386 -bt=nt -q -s -sg src/common/rexgro.c -fo="$GRO" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc rexgro"; }; }
}

common_objs() { # tier
    local tier="$1" ext="o"; [ "$tier" = nt31 ] && ext="obj"
    local list=""
    for s in $COMMON_SRC; do list="$list $OBJ/$tier-$(basename "${s%.c}").$ext"; done
    echo "$list"
}

# --------------------------------------------------------------------------
# Generic component builders. A component lives in src/<name>/ and declares
# its own sources via src/<name>/sources.mk (SRC=, KIND=exe|dll, LIBS=, GUI=).
# --------------------------------------------------------------------------
build_component() {
    local name="$1" dir="src/$1"
    if [ "$name" = shim ]; then build_shim; return; fi
    if [ "$name" = core ]; then build_core; return; fi
    if [ "$name" = setup ]; then build_setup; return; fi
    if [ "$name" = shell ]; then build_shell; return; fi
    if [ "$name" = uni ]; then build_uni; return; fi
    if [ "$name" = kernel ]; then build_kernel; return; fi
    [ -f "$dir/sources.mk" ] || { echo "    (skip $name: no sources.mk yet)"; return 0; }
    local SRC="" KIND="exe" LIBS="" GUI="1" OUT="$name" RC=""
    . "$dir/sources.mk"
    local srcs=""
    for s in $SRC; do srcs="$srcs $dir/$s"; done
    echo "[*] $OUT  ($KIND)"

    # ---- mingw x86 ----
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local objs; objs=$(mg_cc x86 "${REX_MINGW32}-gcc" $srcs)
        local co; co=$(common_objs x86)
        local sub="-mconsole"; [ "$GUI" = 1 ] && sub="-mwindows"
        local rcobj=""
        [ -n "$RC" ] && { rcobj="$OBJ/x86-$OUT.res.o"; "${REX_MINGW32}-windres" -I res "$RC" -O coff -o "$rcobj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres $OUT x86"; }; }
        if [ "$KIND" = dll ]; then
            "${REX_MINGW32}-gcc" -shared $objs $co $rcobj $MG_OSVER \
                -Wl,--out-implib,"$OBJ/x86-$OUT.a" -o "$MGX86/$OUT.dll" $LIBS \
                2>"$OBJ/err" || { cat "$OBJ/err"; fail "link $OUT x86"; }
            say mgx86 dll "$OUT.dll"
        else
            "${REX_MINGW32}-gcc" $sub $objs $co $rcobj $MG_OSVER \
                -o "$MGX86/$OUT.exe" $LIBS \
                2>"$OBJ/err" || { cat "$OBJ/err"; fail "link $OUT x86"; }
            say mgx86 exe "$OUT.exe"
        fi
    fi

    # ---- mingw x64 ----
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local objs; objs=$(mg_cc x64 "${REX_MINGW64}-gcc" $srcs)
        local co; co=$(common_objs x64)
        local sub="-mconsole"; [ "$GUI" = 1 ] && sub="-mwindows"
        local rcobj=""
        [ -n "$RC" ] && { rcobj="$OBJ/x64-$OUT.res.o"; "${REX_MINGW64}-windres" -I res "$RC" -O coff -o "$rcobj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres $OUT x64"; }; }
        if [ "$KIND" = dll ]; then
            "${REX_MINGW64}-gcc" -shared $objs $co $rcobj \
                -Wl,--out-implib,"$OBJ/x64-$OUT.a" -o "$BIN/x64/$OUT.dll" $LIBS \
                2>"$OBJ/err" || { cat "$OBJ/err"; fail "link $OUT x64"; }
            say x64 dll "$OUT.dll"
        else
            "${REX_MINGW64}-gcc" $sub $objs $co $rcobj -o "$BIN/x64/$OUT.exe" $LIBS \
                2>"$OBJ/err" || { cat "$OBJ/err"; fail "link $OUT x64"; }
            say x64 exe "$OUT.exe"
        fi
    fi

    # ---- Open Watcom NT 3.x ----
    if [ "$REX_HAVE_WATCOM" = 1 ] && [ "${NT31:-1}" = 1 ]; then
        local objs; objs=$(wc_cc $srcs)
        local co; co=$(common_objs nt31)
        local fmt="nt"; [ "$GUI" = 1 ] && fmt="nt_win"
        local rt="runtime console=3.10"; [ "$GUI" = 1 ] && rt="runtime windows=3.10"
        if [ "$KIND" = dll ]; then
            wlink SYS nt_dll op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
                name "$BIN/x86/$OUT.dll" file {$objs $co} \
                2>"$OBJ/err" >>"$OBJ/err" || { cat "$OBJ/err"; fail "nt31 $OUT.dll link issue - see log"; }
            [ -f "$BIN/x86/$OUT.dll" ] && say x86 dll "$OUT.dll"
        else
            local wres=""
            if [ -n "$RC" ]; then
                wrc -q -r -bt=nt -i=res -i="$WATCOM/h/nt" -i="$WATCOM/h" "$RC" -fo="$OBJ/nt31-$OUT.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc $OUT issue"; }
                wres="op resource=$OBJ/nt31-$OUT.res"
            fi
            wlink SYS $fmt op quiet op osversion=3.10 file "$GRO" $rt $wres \
                name "$BIN/x86/$OUT.exe" file {$objs $co} \
                2>"$OBJ/err" >>"$OBJ/err" || { cat "$OBJ/err"; fail "nt31 $OUT.exe link issue - see log"; }
            [ -f "$BIN/x86/$OUT.exe" ] && say x86 exe "$OUT.exe"
        fi
    fi
}

# --------------------------------------------------------------------------
# REXSHIM is special: its exports are generated into a .def from the compiled
# object so the DLL exports the exact Win32 names applications import.
# --------------------------------------------------------------------------
build_shim() {
    local dir="src/shim"
    local srcs="$dir/shimapi.c $dir/shimmain.c"
    echo "[*] REXSHIM  (dll)"
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local o1="$OBJ/x86-shimapi.o" o2="$OBJ/x86-shimmain.o" o3="$OBJ/x86-shimapi2.o" o4="$OBJ/x86-shimapi3.o" o5="$OBJ/x86-shimapi4.o" o6="$OBJ/x86-shimapi5.o" o7="$OBJ/x86-shimapi6.o" o8="$OBJ/x86-shimapi7.o" o9="$OBJ/x86-shimapi8.o" o10="$OBJ/x86-shimapi9.o" o11="$OBJ/x86-shimapi10.o" o12="$OBJ/x86-shimapi11.o" o13="$OBJ/x86-shimgen.o" o14="$OBJ/x86-shimapi12.o" o15="$OBJ/x86-shimapi13.o" o16="$OBJ/x86-shimapi14.o" o17="$OBJ/x86-shimapi15.o" o18="$OBJ/x86-shimapi16.o" o19="$OBJ/x86-shimapi17.o" o20="$OBJ/x86-shimapi18.o" o21="$OBJ/x86-shimgen2.o" o22="$OBJ/x86-shimapi19.o" o23="$OBJ/x86-shimapi20.o" o24="$OBJ/x86-shimapi21.o" o25="$OBJ/x86-shimapi22.o" o26="$OBJ/x86-shimapi23.o" o27="$OBJ/x86-shimapi24.o" o28="$OBJ/x86-shimapi25.o" o29="$OBJ/x86-shimapi26.o" o30="$OBJ/x86-shimapi27.o" o31="$OBJ/x86-shimapi28.o" o32="$OBJ/x86-shimapi29.o" o33="$OBJ/x86-shimapi30.o" o34="$OBJ/x86-shimapi31.o" o35="$OBJ/x86-shimapi32.o" o36="$OBJ/x86-shimapi33.o" o37="$OBJ/x86-shimapi34.o" o38="$OBJ/x86-shimapi35.o" o39="$OBJ/x86-shimapi36.o" o40="$OBJ/x86-shimapi37.o" o41="$OBJ/x86-shimapi38.o" o42="$OBJ/x86-shimapi39.o" o43="$OBJ/x86-shimapi40.o" o44="$OBJ/x86-shimapi41.o" o45="$OBJ/x86-shimapi42.o" o46="$OBJ/x86-shimapi43.o" o47="$OBJ/x86-shimapi44.o" o48="$OBJ/x86-shimapi45.o" o49="$OBJ/x86-shimapi46.o" o50="$OBJ/x86-shimapi49.o" o51="$OBJ/x86-shimapi50.o" o52="$OBJ/x86-shimapi51.o" o53="$OBJ/x86-shimapi52.o" o54="$OBJ/x86-shimapi53.o" o55="$OBJ/x86-shimapi54.o" o56="$OBJ/x86-shimapi55.o" o57="$OBJ/x86-shimapi47.o" o58="$OBJ/x86-shimapi60.o" o59="$OBJ/x86-shimapi56.o" o60="$OBJ/x86-shimapi48.o" o61="$OBJ/x86-shimapi61.o" o62="$OBJ/x86-shimapi70.o" o63="$OBJ/x86-shimapi71.o" o64="$OBJ/x86-shimapi72.o" o65="$OBJ/x86-shimapi73.o" o66="$OBJ/x86-shimapi74.o" o67="$OBJ/x86-shimapi75.o" o68="$OBJ/x86-shimapi76.o" o69="$OBJ/x86-shimapi77.o" o70="$OBJ/x86-shimapi78.o" o71="$OBJ/x86-shimapi79.o" o72="$OBJ/x86-shimapi80.o" o73="$OBJ/x86-shimapi81.o" o74="$OBJ/x86-shimapi82.o" o75="$OBJ/x86-shimapi83.o" o76="$OBJ/x86-shimapi84.o" o77="$OBJ/x86-shimapi85.o" o78="$OBJ/x86-shimapi86.o" o79="$OBJ/x86-shimapi87.o" o80="$OBJ/x86-shimapi88.o" o81="$OBJ/x86-shimapi89.o" o82="$OBJ/x86-shimapi90.o" o83="$OBJ/x86-shimapi91.o" o84="$OBJ/x86-shimapi92.o" o85="$OBJ/x86-shimapi93.o" o86="$OBJ/x86-shimapi94.o" o87="$OBJ/x86-shimapi95.o" o88="$OBJ/x86-shimapi96.o" o89="$OBJ/x86-shimapi97.o" o90="$OBJ/x86-shimapi98.o" o91="$OBJ/x86-shimapi99.o" o92="$OBJ/x86-shimapi100.o" o93="$OBJ/x86-shimapi101.o" o94="$OBJ/x86-shimapi102.o" o95="$OBJ/x86-shimapi103.o" o96="$OBJ/x86-shimapi104.o" o97="$OBJ/x86-shimapi105.o" o98="$OBJ/x86-shimapi106.o" o99="$OBJ/x86-shimapi107.o"
        for s in shimapi shimmain shimapi2 shimapi3 shimapi4 shimapi5 shimapi6 shimapi7 shimapi8 shimapi9 shimapi10 shimapi11 shimapi12 shimapi13 shimapi14 shimapi15 shimapi16 shimapi17 shimapi18 shimapi19 shimapi20 shimapi21 shimapi22 shimapi23 shimapi24 shimapi25 shimapi26 shimapi27 shimapi28 shimapi29 shimapi30 shimapi31 shimapi32 shimapi33 shimapi34 shimapi35 shimapi36 shimapi37 shimapi38 shimapi39 shimapi40 shimapi41 shimapi42 shimapi43 shimapi44 shimapi45 shimapi46 shimapi49 shimapi50 shimapi51 shimapi52 shimapi53 shimapi54 shimapi55 shimapi47 shimapi60 shimapi56 shimapi48 shimapi61 shimapi70 shimapi71 shimapi72 shimapi73 shimapi74 shimapi75 shimapi76 shimapi77 shimapi78 shimapi79 shimapi80 shimapi81 shimapi82 shimapi83 shimapi84 shimapi85 shimapi86 shimapi87 shimapi88 shimapi89 shimapi90 shimapi91 shimapi92 shimapi93 shimapi94 shimapi95 shimapi96 shimapi97 shimapi98 shimapi99 shimapi100 shimapi101 shimapi102 shimapi103 shimapi104 shimapi105 shimapi106 shimapi107 shimgen2 shimgen; do
            "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/$s.c" -o "$OBJ/x86-$s.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "$s x86"; }
        done
        "${REX_MINGW32}-windres" -I res res/rexshim.rc -O coff -o "$OBJ/x86-REXSHIM.res.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres REXSHIM x86"; }
        "$HERE/build/mkdef.sh" "${REX_MINGW32}-nm" "$dir/exports.txt" REXSHIM.DLL "$OBJ/REXSHIM32.def" "$o1" "$o2" "$o3" "$o4" "$o5" "$o6" "$o7" "$o8" "$o9" "$o10" "$o11" "$o12" "$o13" "$o14" "$o15" "$o16" "$o17" "$o18" "$o19" "$o20" "$o21" "$o22" "$o23" "$o24" "$o25" "$o26" "$o27" "$o28" "$o29" "$o30" "$o31" "$o32" "$o33" "$o34" "$o35" "$o36" "$o37" "$o38" "$o39" "$o40" "$o41" "$o42" "$o43" "$o44" "$o45" "$o46" "$o47" "$o48" "$o49" "$o50" "$o51" "$o52" "$o53" "$o54" "$o55" "$o56" "$o57" "$o58" "$o59" "$o60" "$o61" "$o62" "$o63" "$o64" "$o65" "$o66" "$o67" "$o68" "$o69" "$o70" "$o71" "$o72" "$o73" "$o74" "$o75" "$o76" "$o77" "$o78" "$o79" "$o80" "$o81" "$o82" "$o83" "$o84" "$o85" "$o86" "$o87" "$o88" "$o89" "$o90" "$o91" "$o92" "$o93" "$o94" "$o95" "$o96" "$o97" "$o98" "$o99"
        "${REX_MINGW32}-gcc" -shared "$o1" "$o2" "$o3" "$o4" "$o5" "$o6" "$o7" "$o8" "$o9" "$o10" "$o11" "$o12" "$o13" "$o14" "$o15" "$o16" "$o17" "$o18" "$o19" "$o20" "$o21" "$o22" "$o23" "$o24" "$o25" "$o26" "$o27" "$o28" "$o29" "$o30" "$o31" "$o32" "$o33" "$o34" "$o35" "$o36" "$o37" "$o38" "$o39" "$o40" "$o41" "$o42" "$o43" "$o44" "$o45" "$o46" "$o47" "$o48" "$o49" "$o50" "$o51" "$o52" "$o53" "$o54" "$o55" "$o56" "$o57" "$o58" "$o59" "$o60" "$o61" "$o62" "$o63" "$o64" "$o65" "$o66" "$o67" "$o68" "$o69" "$o70" "$o71" "$o72" "$o73" "$o74" "$o75" "$o76" "$o77" "$o78" "$o79" "$o80" "$o81" "$o82" "$o83" "$o84" "$o85" "$o86" "$o87" "$o88" "$o89" "$o90" "$o91" "$o92" "$o93" "$o94" "$o95" "$o96" "$o97" "$o98" "$o99" "$OBJ/REXSHIM32.def" $MG_OSVER \
            "$OBJ/x86-REXSHIM.res.o" -o "$MGX86/REXSHIM.dll" -lkernel32 -luser32 -ladvapi32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXSHIM x86"; }
        say mgx86 dll "REXSHIM.dll"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local o1="$OBJ/x64-shimapi.o" o2="$OBJ/x64-shimmain.o" o3="$OBJ/x64-shimapi2.o" o4="$OBJ/x64-shimapi3.o" o5="$OBJ/x64-shimapi4.o" o6="$OBJ/x64-shimapi5.o" o7="$OBJ/x64-shimapi6.o" o8="$OBJ/x64-shimapi7.o" o9="$OBJ/x64-shimapi8.o" o10="$OBJ/x64-shimapi9.o" o11="$OBJ/x64-shimapi10.o" o12="$OBJ/x64-shimapi11.o" o13="$OBJ/x64-shimgen.o" o14="$OBJ/x64-shimapi12.o" o15="$OBJ/x64-shimapi13.o" o16="$OBJ/x64-shimapi14.o" o17="$OBJ/x64-shimapi15.o" o18="$OBJ/x64-shimapi16.o" o19="$OBJ/x64-shimapi17.o" o20="$OBJ/x64-shimapi18.o" o21="$OBJ/x64-shimgen2.o" o22="$OBJ/x64-shimapi19.o" o23="$OBJ/x64-shimapi20.o" o24="$OBJ/x64-shimapi21.o" o25="$OBJ/x64-shimapi22.o" o26="$OBJ/x64-shimapi23.o" o27="$OBJ/x64-shimapi24.o" o28="$OBJ/x64-shimapi25.o" o29="$OBJ/x64-shimapi26.o" o30="$OBJ/x64-shimapi27.o" o31="$OBJ/x64-shimapi28.o" o32="$OBJ/x64-shimapi29.o" o33="$OBJ/x64-shimapi30.o" o34="$OBJ/x64-shimapi31.o" o35="$OBJ/x64-shimapi32.o" o36="$OBJ/x64-shimapi33.o" o37="$OBJ/x64-shimapi34.o" o38="$OBJ/x64-shimapi35.o" o39="$OBJ/x64-shimapi36.o" o40="$OBJ/x64-shimapi37.o" o41="$OBJ/x64-shimapi38.o" o42="$OBJ/x64-shimapi39.o" o43="$OBJ/x64-shimapi40.o" o44="$OBJ/x64-shimapi41.o" o45="$OBJ/x64-shimapi42.o" o46="$OBJ/x64-shimapi43.o" o47="$OBJ/x64-shimapi44.o" o48="$OBJ/x64-shimapi45.o" o49="$OBJ/x64-shimapi46.o" o50="$OBJ/x64-shimapi49.o" o51="$OBJ/x64-shimapi50.o" o52="$OBJ/x64-shimapi51.o" o53="$OBJ/x64-shimapi52.o" o54="$OBJ/x64-shimapi53.o" o55="$OBJ/x64-shimapi54.o" o56="$OBJ/x64-shimapi55.o" o57="$OBJ/x64-shimapi47.o" o58="$OBJ/x64-shimapi60.o" o59="$OBJ/x64-shimapi56.o" o60="$OBJ/x64-shimapi48.o" o61="$OBJ/x64-shimapi61.o" o62="$OBJ/x64-shimapi70.o" o63="$OBJ/x64-shimapi71.o" o64="$OBJ/x64-shimapi72.o" o65="$OBJ/x64-shimapi73.o" o66="$OBJ/x64-shimapi74.o" o67="$OBJ/x64-shimapi75.o" o68="$OBJ/x64-shimapi76.o" o69="$OBJ/x64-shimapi77.o" o70="$OBJ/x64-shimapi78.o" o71="$OBJ/x64-shimapi79.o" o72="$OBJ/x64-shimapi80.o" o73="$OBJ/x64-shimapi81.o" o74="$OBJ/x64-shimapi82.o" o75="$OBJ/x64-shimapi83.o" o76="$OBJ/x64-shimapi84.o" o77="$OBJ/x64-shimapi85.o" o78="$OBJ/x64-shimapi86.o" o79="$OBJ/x64-shimapi87.o" o80="$OBJ/x64-shimapi88.o" o81="$OBJ/x64-shimapi89.o" o82="$OBJ/x64-shimapi90.o" o83="$OBJ/x64-shimapi91.o" o84="$OBJ/x64-shimapi92.o" o85="$OBJ/x64-shimapi93.o" o86="$OBJ/x64-shimapi94.o" o87="$OBJ/x64-shimapi95.o" o88="$OBJ/x64-shimapi96.o" o89="$OBJ/x64-shimapi97.o" o90="$OBJ/x64-shimapi98.o" o91="$OBJ/x64-shimapi99.o" o92="$OBJ/x64-shimapi100.o" o93="$OBJ/x64-shimapi101.o" o94="$OBJ/x64-shimapi102.o" o95="$OBJ/x64-shimapi103.o" o96="$OBJ/x64-shimapi104.o" o97="$OBJ/x64-shimapi105.o" o98="$OBJ/x64-shimapi106.o" o99="$OBJ/x64-shimapi107.o"
        for s in shimapi shimmain shimapi2 shimapi3 shimapi4 shimapi5 shimapi6 shimapi7 shimapi8 shimapi9 shimapi10 shimapi11 shimapi12 shimapi13 shimapi14 shimapi15 shimapi16 shimapi17 shimapi18 shimapi19 shimapi20 shimapi21 shimapi22 shimapi23 shimapi24 shimapi25 shimapi26 shimapi27 shimapi28 shimapi29 shimapi30 shimapi31 shimapi32 shimapi33 shimapi34 shimapi35 shimapi36 shimapi37 shimapi38 shimapi39 shimapi40 shimapi41 shimapi42 shimapi43 shimapi44 shimapi45 shimapi46 shimapi49 shimapi50 shimapi51 shimapi52 shimapi53 shimapi54 shimapi55 shimapi47 shimapi60 shimapi56 shimapi48 shimapi61 shimapi70 shimapi71 shimapi72 shimapi73 shimapi74 shimapi75 shimapi76 shimapi77 shimapi78 shimapi79 shimapi80 shimapi81 shimapi82 shimapi83 shimapi84 shimapi85 shimapi86 shimapi87 shimapi88 shimapi89 shimapi90 shimapi91 shimapi92 shimapi93 shimapi94 shimapi95 shimapi96 shimapi97 shimapi98 shimapi99 shimapi100 shimapi101 shimapi102 shimapi103 shimapi104 shimapi105 shimapi106 shimapi107 shimgen2 shimgen; do
            "${REX_MINGW64}-gcc" -c -O2 -std=gnu89 $INC "$dir/$s.c" -o "$OBJ/x64-$s.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "$s x64"; }
        done
        "${REX_MINGW64}-windres" -I res res/rexshim.rc -O coff -o "$OBJ/x64-REXSHIM.res.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres REXSHIM x64"; }
        "$HERE/build/mkdef.sh" "${REX_MINGW64}-nm" "$dir/exports.txt" REXSHIM.DLL "$OBJ/REXSHIM64.def" "$o1" "$o2" "$o3" "$o4" "$o5" "$o6" "$o7" "$o8" "$o9" "$o10" "$o11" "$o12" "$o13" "$o14" "$o15" "$o16" "$o17" "$o18" "$o19" "$o20" "$o21" "$o22" "$o23" "$o24" "$o25" "$o26" "$o27" "$o28" "$o29" "$o30" "$o31" "$o32" "$o33" "$o34" "$o35" "$o36" "$o37" "$o38" "$o39" "$o40" "$o41" "$o42" "$o43" "$o44" "$o45" "$o46" "$o47" "$o48" "$o49" "$o50" "$o51" "$o52" "$o53" "$o54" "$o55" "$o56" "$o57" "$o58" "$o59" "$o60" "$o61" "$o62" "$o63" "$o64" "$o65" "$o66" "$o67" "$o68" "$o69" "$o70" "$o71" "$o72" "$o73" "$o74" "$o75" "$o76" "$o77" "$o78" "$o79" "$o80" "$o81" "$o82" "$o83" "$o84" "$o85" "$o86" "$o87" "$o88" "$o89" "$o90" "$o91" "$o92" "$o93" "$o94" "$o95" "$o96" "$o97" "$o98" "$o99"
        "${REX_MINGW64}-gcc" -shared "$o1" "$o2" "$o3" "$o4" "$o5" "$o6" "$o7" "$o8" "$o9" "$o10" "$o11" "$o12" "$o13" "$o14" "$o15" "$o16" "$o17" "$o18" "$o19" "$o20" "$o21" "$o22" "$o23" "$o24" "$o25" "$o26" "$o27" "$o28" "$o29" "$o30" "$o31" "$o32" "$o33" "$o34" "$o35" "$o36" "$o37" "$o38" "$o39" "$o40" "$o41" "$o42" "$o43" "$o44" "$o45" "$o46" "$o47" "$o48" "$o49" "$o50" "$o51" "$o52" "$o53" "$o54" "$o55" "$o56" "$o57" "$o58" "$o59" "$o60" "$o61" "$o62" "$o63" "$o64" "$o65" "$o66" "$o67" "$o68" "$o69" "$o70" "$o71" "$o72" "$o73" "$o74" "$o75" "$o76" "$o77" "$o78" "$o79" "$o80" "$o81" "$o82" "$o83" "$o84" "$o85" "$o86" "$o87" "$o88" "$o89" "$o90" "$o91" "$o92" "$o93" "$o94" "$o95" "$o96" "$o97" "$o98" "$o99" "$OBJ/REXSHIM64.def" \
            "$OBJ/x64-REXSHIM.res.o" -o "$BIN/x64/REXSHIM.dll" -lkernel32 -luser32 -ladvapi32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXSHIM x64"; }
        say x64 dll "REXSHIM.dll"
    fi
    # ---- NT 3.1 : Open Watcom, exact exports via wdis-derived EXPORT list ----
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local w1="$OBJ/nt31-shimapi.obj" w2="$OBJ/nt31-shimapi2.obj" w3="$OBJ/nt31-shimmain.obj" w4="$OBJ/nt31-shimapi3.obj" w5="$OBJ/nt31-shimapi4.obj" w6="$OBJ/nt31-shimapi5.obj" w7="$OBJ/nt31-shimapi6.obj" w8="$OBJ/nt31-shimapi7.obj" w9="$OBJ/nt31-shimapi8.obj" w10="$OBJ/nt31-shimapi9.obj" w11="$OBJ/nt31-shimapi10.obj" w12="$OBJ/nt31-shimapi11.obj" w13="$OBJ/nt31-shimgen.obj" w14="$OBJ/nt31-shimapi12.obj" w15="$OBJ/nt31-shimapi13.obj" w16="$OBJ/nt31-shimapi14.obj" w17="$OBJ/nt31-shimapi15.obj" w18="$OBJ/nt31-shimapi16.obj" w19="$OBJ/nt31-shimapi17.obj" w20="$OBJ/nt31-shimapi18.obj" w21="$OBJ/nt31-shimgen2.obj" w22="$OBJ/nt31-shimapi19.obj" w23="$OBJ/nt31-shimapi20.obj" w24="$OBJ/nt31-shimapi21.obj" w25="$OBJ/nt31-shimapi22.obj" w26="$OBJ/nt31-shimapi23.obj" w27="$OBJ/nt31-shimapi24.obj" w28="$OBJ/nt31-shimapi25.obj" w29="$OBJ/nt31-shimapi26.obj" w30="$OBJ/nt31-shimapi27.obj" w31="$OBJ/nt31-shimapi28.obj" w32="$OBJ/nt31-shimapi29.obj" w33="$OBJ/nt31-shimapi30.obj" w34="$OBJ/nt31-shimapi31.obj" w35="$OBJ/nt31-shimapi32.obj" w36="$OBJ/nt31-shimapi33.obj" w37="$OBJ/nt31-shimapi34.obj" w38="$OBJ/nt31-shimapi35.obj" w39="$OBJ/nt31-shimapi36.obj" w40="$OBJ/nt31-shimapi37.obj" w41="$OBJ/nt31-shimapi38.obj" w42="$OBJ/nt31-shimapi39.obj" w43="$OBJ/nt31-shimapi40.obj" w44="$OBJ/nt31-shimapi41.obj" w45="$OBJ/nt31-shimapi42.obj" w46="$OBJ/nt31-shimapi43.obj" w47="$OBJ/nt31-shimapi44.obj" w48="$OBJ/nt31-shimapi45.obj" w49="$OBJ/nt31-shimapi46.obj" w50="$OBJ/nt31-shimapi49.obj" w51="$OBJ/nt31-shimapi50.obj" w52="$OBJ/nt31-shimapi51.obj" w53="$OBJ/nt31-shimapi52.obj" w54="$OBJ/nt31-shimapi53.obj" w55="$OBJ/nt31-shimapi54.obj" w56="$OBJ/nt31-shimapi55.obj" w57="$OBJ/nt31-shimapi47.obj" w58="$OBJ/nt31-shimapi60.obj" w59="$OBJ/nt31-shimapi56.obj" w60="$OBJ/nt31-shimapi48.obj" w61="$OBJ/nt31-shimapi61.obj" w62="$OBJ/nt31-shimapi70.obj" w63="$OBJ/nt31-shimapi71.obj" w64="$OBJ/nt31-shimapi72.obj" w65="$OBJ/nt31-shimapi73.obj" w66="$OBJ/nt31-shimapi74.obj" w67="$OBJ/nt31-shimapi75.obj" w68="$OBJ/nt31-shimapi76.obj" w69="$OBJ/nt31-shimapi77.obj" w70="$OBJ/nt31-shimapi78.obj" w71="$OBJ/nt31-shimapi79.obj" w72="$OBJ/nt31-shimapi80.obj" w73="$OBJ/nt31-shimapi81.obj" w74="$OBJ/nt31-shimapi82.obj" w75="$OBJ/nt31-shimapi83.obj" w76="$OBJ/nt31-shimapi84.obj" w77="$OBJ/nt31-shimapi85.obj" w78="$OBJ/nt31-shimapi86.obj" w79="$OBJ/nt31-shimapi87.obj" w80="$OBJ/nt31-shimapi88.obj" w81="$OBJ/nt31-shimapi89.obj" w82="$OBJ/nt31-shimapi90.obj" w83="$OBJ/nt31-shimapi91.obj" w84="$OBJ/nt31-shimapi92.obj" w85="$OBJ/nt31-shimapi93.obj" w86="$OBJ/nt31-shimapi94.obj" w87="$OBJ/nt31-shimapi95.obj" w88="$OBJ/nt31-shimapi96.obj" w89="$OBJ/nt31-shimapi97.obj" w90="$OBJ/nt31-shimapi98.obj" w91="$OBJ/nt31-shimapi99.obj" w92="$OBJ/nt31-shimapi100.obj" w93="$OBJ/nt31-shimapi101.obj" w94="$OBJ/nt31-shimapi102.obj" w95="$OBJ/nt31-shimapi103.obj" w96="$OBJ/nt31-shimapi104.obj" w97="$OBJ/nt31-shimapi105.obj" w98="$OBJ/nt31-shimapi106.obj" w99="$OBJ/nt31-shimapi107.obj"
        for s in shimapi shimapi2 shimmain shimapi3 shimapi4 shimapi5 shimapi6 shimapi7 shimapi8 shimapi9 shimapi10 shimapi11 shimapi12 shimapi13 shimapi14 shimapi15 shimapi16 shimapi17 shimapi18 shimapi19 shimapi20 shimapi21 shimapi22 shimapi23 shimapi24 shimapi25 shimapi26 shimapi27 shimapi28 shimapi29 shimapi30 shimapi31 shimapi32 shimapi33 shimapi34 shimapi35 shimapi36 shimapi37 shimapi38 shimapi39 shimapi40 shimapi41 shimapi42 shimapi43 shimapi44 shimapi45 shimapi46 shimapi49 shimapi50 shimapi51 shimapi52 shimapi53 shimapi54 shimapi55 shimapi47 shimapi60 shimapi56 shimapi48 shimapi61 shimapi70 shimapi71 shimapi72 shimapi73 shimapi74 shimapi75 shimapi76 shimapi77 shimapi78 shimapi79 shimapi80 shimapi81 shimapi82 shimapi83 shimapi84 shimapi85 shimapi86 shimapi87 shimapi88 shimapi89 shimapi90 shimapi91 shimapi92 shimapi93 shimapi94 shimapi95 shimapi96 shimapi97 shimapi98 shimapi99 shimapi100 shimapi101 shimapi102 shimapi103 shimapi104 shimapi105 shimapi106 shimapi107 shimgen2 shimgen; do
            wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/$s.c" -fo="$OBJ/nt31-$s.obj" 2>"$OBJ/err" || { rm -f "$OBJ/nt31-$s.obj"; cat "$OBJ/err"; fail "wcc $s"; }
        done
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexshim_nt.exp" "$w1" "$w2" "$w3" "$w4" "$w5" "$w6" "$w7" "$w8" "$w9" "$w10" "$w11" "$w12" "$w13" "$w14" "$w15" "$w16" "$w17" "$w18" "$w19" "$w20" "$w21" "$w22" "$w23" "$w24" "$w25" "$w26" "$w27" "$w28" "$w29" "$w30" "$w31" "$w32" "$w33" "$w34" "$w35" "$w36" "$w37" "$w38" "$w39" "$w40" "$w41" "$w42" "$w43" "$w44" "$w45" "$w46" "$w47" "$w48" "$w49" "$w50" "$w51" "$w52" "$w53" "$w54" "$w55" "$w56" "$w57" "$w58" "$w59" "$w60" "$w61" "$w62" "$w63" "$w64" "$w65" "$w66" "$w67" "$w68" "$w69" "$w70" "$w71" "$w72" "$w73" "$w74" "$w75" "$w76" "$w77" "$w78" "$w79" "$w80" "$w81" "$w82" "$w83" "$w84" "$w85" "$w86" "$w87" "$w88" "$w89" "$w90" "$w91" "$w92" "$w93" "$w94" "$w95" "$w96" "$w97" "$w98" "$w99" 2>/dev/null
        wrc -q -r -bt=nt -i=res -i="$WATCOM/h/nt" -i="$WATCOM/h" res/rexshim.rc -fo="$OBJ/nt31-REXSHIM.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc REXSHIM"; }
        wlink SYS nt_dll op quiet op map="$OBJ/REXSHIM.map" op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$OBJ/nt31-REXSHIM.res" name "$BIN/x86/REXSHIM.dll" \
            file {$w1 $w2 $w3 $w4 $w5 $w6 $w7 $w8 $w9 $w10 $w11 $w12 $w13 $w14 $w15 $w16 $w17 $w18 $w19 $w20 $w21 $w22 $w23 $w24 $w25 $w26 $w27 $w28 $w29 $w30 $w31 $w32 $w33 $w34 $w35 $w36 $w37 $w38 $w39 $w40 $w41 $w42 $w43 $w44 $w45 $w46 $w47 $w48 $w49 $w50 $w51 $w52 $w53 $w54 $w55 $w56 $w57 $w58 $w59 $w60 $w61 $w62 $w63 $w64 $w65 $w66 $w67 $w68 $w69 $w70 $w71 $w72 $w73 $w74 $w75 $w76 $w77 $w78 $w79 $w80 $w81 $w82 $w83 $w84 $w85 $w86 $w87 $w88 $w89 $w90 $w91 $w92 $w93 $w94 $w95 $w96 $w97 $w98 $w99} @"$OBJ/rexshim_nt.exp" 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXSHIM link issue"
        [ -f "$BIN/x86/REXSHIM.dll" ] && say x86 dll "REXSHIM.dll"
    fi
}

# --------------------------------------------------------------------------
# REXCORE directory yields two binaries: REXPATCH.EXE (the import patcher,
# freestanding/console) and REXCORE.DLL (the runtime spoof/redirect layer).
# --------------------------------------------------------------------------
build_core() {
    local dir="src/core"
    echo "[*] REXPATCH (exe) + REXCORE (dll)"
    # ---- REXPATCH.EXE : mingw x86/x64 ----
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        "${REX_MINGW32}-gcc" -O2 -std=gnu89 $INC "$dir/rexpe.c" "$dir/rexpatch.c" \
            -o "$MGX86/REXPATCH.exe" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPATCH x86"; }
        say mgx86 exe "REXPATCH.exe"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        "${REX_MINGW64}-gcc" -O2 -std=gnu89 $INC "$dir/rexpe.c" "$dir/rexpatch.c" \
            -o "$BIN/x64/REXPATCH.exe" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPATCH x64"; }
        say x64 exe "REXPATCH.exe"
    fi
    # ---- REXCORE.DLL : mingw x86/x64 ----
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local co; co=$(common_objs x86)
        mg_cc x86 "${REX_MINGW32}-gcc" "$dir/rexcore.c" >/dev/null
        "${REX_MINGW32}-gcc" -shared -Wl,--kill-at "$OBJ/x86-rexcore.o" $co $MG_OSVER \
            -o "$MGX86/REXCORE.dll" -lkernel32 -luser32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCORE x86"; }
        say mgx86 dll "REXCORE.dll"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local co; co=$(common_objs x64)
        mg_cc x64 "${REX_MINGW64}-gcc" "$dir/rexcore.c" >/dev/null
        "${REX_MINGW64}-gcc" -shared -Wl,--kill-at "$OBJ/x64-rexcore.o" $co \
            -o "$BIN/x64/REXCORE.dll" -lkernel32 -luser32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCORE x64"; }
        say x64 dll "REXCORE.dll"
    fi
    # ---- NT 3.x : Open Watcom (REXPATCH console + REXCORE dll) ----
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local co; co=$(common_objs nt31)
        wc_cc "$dir/rexpe.c" "$dir/rexpatch.c" >/dev/null
        wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 name "$BIN/x86/REXPATCH.exe" \
            file {"$OBJ/nt31-rexpe.obj" "$OBJ/nt31-rexpatch.obj"} \
            2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXPATCH link issue"
        [ -f "$BIN/x86/REXPATCH.exe" ] && say x86 exe "REXPATCH.exe"
        # REXCORE for NT 3.1: exact exports via the wdis-derived EXPORT list.
        wc_cc "$dir/rexcore.c" >/dev/null
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexcore_nt.exp" "$OBJ/nt31-rexcore.obj" 2>/dev/null
        wlink SYS nt_dll op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 name "$BIN/x86/REXCORE.dll" \
            file {"$OBJ/nt31-rexcore.obj" $co} @"$OBJ/rexcore_nt.exp" \
            2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXCORE link issue"
        [ -f "$BIN/x86/REXCORE.dll" ] && say x86 dll "REXCORE.dll"
    fi
}

# --------------------------------------------------------------------------
# setup directory yields REXSETUP.EXE and REXUNINS.EXE (share rexshort.c).
# --------------------------------------------------------------------------
build_setup() {
    local dir="src/setup"
    local LNKLIBS="-lole32 -luuid -lshell32 -ladvapi32 -luser32 -lkernel32"
    echo "[*] REXSETUP (exe) + REXUNINS (exe)"
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local co; co=$(common_objs x86)
        mg_cc x86 "${REX_MINGW32}-gcc" "$dir/rexshort.c" "$dir/rexsetup.c" "$dir/rexunins.c" "src/core/rexpe.c" >/dev/null
        "${REX_MINGW32}-windres" -I res res/rexsetup.rc -O coff -o "$OBJ/x86-REXSETUP.res.o" 2>/dev/null
        "${REX_MINGW32}-windres" -I res res/rexunins.rc -O coff -o "$OBJ/x86-REXUNINS.res.o" 2>/dev/null
        "${REX_MINGW32}-gcc" -mwindows "$OBJ/x86-rexshort.o" "$OBJ/x86-rexsetup.o" "$OBJ/x86-rexpe.o" $co "$OBJ/x86-REXSETUP.res.o" $MG_OSVER -o "$MGX86/REXSETUP.exe" $LNKLIBS 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXSETUP x86"; }
        say mgx86 exe "REXSETUP.exe"
        "${REX_MINGW32}-gcc" -mwindows "$OBJ/x86-rexshort.o" "$OBJ/x86-rexunins.o" $co "$OBJ/x86-REXUNINS.res.o" $MG_OSVER -o "$MGX86/REXUNINS.exe" $LNKLIBS 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXUNINS x86"; }
        say mgx86 exe "REXUNINS.exe"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local co; co=$(common_objs x64)
        mg_cc x64 "${REX_MINGW64}-gcc" "$dir/rexshort.c" "$dir/rexsetup.c" "$dir/rexunins.c" "src/core/rexpe.c" >/dev/null
        "${REX_MINGW64}-windres" -I res res/rexsetup.rc -O coff -o "$OBJ/x64-REXSETUP.res.o" 2>/dev/null
        "${REX_MINGW64}-windres" -I res res/rexunins.rc -O coff -o "$OBJ/x64-REXUNINS.res.o" 2>/dev/null
        "${REX_MINGW64}-gcc" -mwindows "$OBJ/x64-rexshort.o" "$OBJ/x64-rexsetup.o" "$OBJ/x64-rexpe.o" $co "$OBJ/x64-REXSETUP.res.o" -o "$BIN/x64/REXSETUP.exe" $LNKLIBS 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXSETUP x64"; }
        say x64 exe "REXSETUP.exe"
        "${REX_MINGW64}-gcc" -mwindows "$OBJ/x64-rexshort.o" "$OBJ/x64-rexunins.o" $co "$OBJ/x64-REXUNINS.res.o" -o "$BIN/x64/REXUNINS.exe" $LNKLIBS 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXUNINS x64"; }
        say x64 exe "REXUNINS.exe"
    fi
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        # NT 3.1: Program Manager path only; compile out the IShellLink code.
        local co; co=$(common_objs nt31)
        for s in rexshort rexsetup rexunins; do
            wcc386 -bt=nt -q -s -sg -w2 -oaxt $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" \
                "$dir/$s.c" -fo="$OBJ/nt31-$s.obj" 2>"$OBJ/err" || { fail "nt31 $s compile issue"; cat "$OBJ/err" | head -3; }
        done
        wc_cc "src/core/rexpe.c" >/dev/null
        for r in REXSETUP REXUNINS; do
            wrc -q -r -bt=nt -i=res -i="$WATCOM/h/nt" -i="$WATCOM/h" "res/$(echo $r | tr A-Z a-z).rc" -fo="$OBJ/nt31-$r.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc $r issue"; }
        done
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$OBJ/nt31-REXSETUP.res" name "$BIN/x86/REXSETUP.exe" \
            file {"$OBJ/nt31-rexshort.obj" "$OBJ/nt31-rexsetup.obj" "$OBJ/nt31-rexpe.obj" $co} \
            2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXSETUP link issue"
        [ -f "$BIN/x86/REXSETUP.exe" ] && say x86 exe "REXSETUP.exe"
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$OBJ/nt31-REXUNINS.res" name "$BIN/x86/REXUNINS.exe" \
            file {"$OBJ/nt31-rexshort.obj" "$OBJ/nt31-rexunins.obj" $co} \
            2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXUNINS link issue"
        [ -f "$BIN/x86/REXUNINS.exe" ] && say x86 exe "REXUNINS.exe"
        # REXRUND.EXE: RUNDLL32 for NT 3.x (REXCORE starts it in RUNDLL32's place)
        wcc386 -bt=nt -q -s -sg -w2 -oaxt $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" \
            "src/loader/rexrund.c" -fo="$OBJ/nt31-rexrund.obj" 2>"$OBJ/err" || { fail "nt31 rexrund compile issue"; cat "$OBJ/err" | head -3; }
        wlink SYS nt_win op quiet op osversion=3.10 runtime windows=3.10 name "$BIN/x86/REXRUND.exe" \
            file {"$OBJ/nt31-rexrund.obj"} 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXRUND link issue"
        [ -f "$BIN/x86/REXRUND.exe" ] && say x86 exe "REXRUND.exe"
    fi
}

# --------------------------------------------------------------------------
# shell directory yields REXCFG.EXE and REXPROP.DLL (share rexcompat.c).
# --------------------------------------------------------------------------
build_shell() {
    local dir="src/shell"
    echo "[*] REXCFG (exe) + REXPROP (dll)"
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local co; co=$(common_objs x86)
        mg_cc x86 "${REX_MINGW32}-gcc" "$dir/rexcompat.c" "$dir/rexcfg.c" "$dir/rexprop.c" >/dev/null
        "${REX_MINGW32}-windres" -I res res/rexcfg.rc  -O coff -o "$OBJ/x86-REXCFG.res.o"  2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres REXCFG x86"; }
        "${REX_MINGW32}-windres" -I res res/rexprop.rc -O coff -o "$OBJ/x86-REXPROP.res.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres REXPROP x86"; }
        "${REX_MINGW32}-gcc" -mwindows "$OBJ/x86-rexcfg.o" "$OBJ/x86-rexcompat.o" $co "$OBJ/x86-REXCFG.res.o" $MG_OSVER -o "$MGX86/REXCFG.exe" -luser32 -lkernel32 -lgdi32 -lcomctl32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCFG x86"; }
        say mgx86 exe "REXCFG.exe"
        "${REX_MINGW32}-gcc" -shared -Wl,--kill-at "$OBJ/x86-rexprop.o" "$OBJ/x86-rexcompat.o" $co "$OBJ/x86-REXPROP.res.o" $MG_OSVER -o "$MGX86/REXPROP.dll" -lole32 -luuid -lshell32 -lcomctl32 -luser32 -lgdi32 -ladvapi32 -lkernel32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPROP x86"; }
        say mgx86 dll "REXPROP.dll"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local co; co=$(common_objs x64)
        mg_cc x64 "${REX_MINGW64}-gcc" "$dir/rexcompat.c" "$dir/rexcfg.c" "$dir/rexprop.c" >/dev/null
        "${REX_MINGW64}-windres" -I res res/rexcfg.rc  -O coff -o "$OBJ/x64-REXCFG.res.o"  2>/dev/null
        "${REX_MINGW64}-windres" -I res res/rexprop.rc -O coff -o "$OBJ/x64-REXPROP.res.o" 2>/dev/null
        "${REX_MINGW64}-gcc" -mwindows "$OBJ/x64-rexcfg.o" "$OBJ/x64-rexcompat.o" $co "$OBJ/x64-REXCFG.res.o" -o "$BIN/x64/REXCFG.exe" -luser32 -lkernel32 -lgdi32 -lcomctl32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCFG x64"; }
        say x64 exe "REXCFG.exe"
        "${REX_MINGW64}-gcc" -shared -Wl,--kill-at "$OBJ/x64-rexprop.o" "$OBJ/x64-rexcompat.o" $co "$OBJ/x64-REXPROP.res.o" -o "$BIN/x64/REXPROP.dll" -lole32 -luuid -lshell32 -lcomctl32 -luser32 -lgdi32 -ladvapi32 -lkernel32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPROP x64"; }
        say x64 dll "REXPROP.dll"
    fi
    # ---- universal x86 (NT 3.1 -> XP, 9x): Open Watcom, static CRT --------
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local co; co=$(common_objs nt31)
        wc_cc "$dir/rexcompat.c" "$dir/rexcfg.c" "$dir/rexprop.c" >/dev/null
        wrc -q -r -bt=nt -i=res -i=src/shell -i="$WATCOM/h/nt" -i="$WATCOM/h" \
            res/rexcfg.rc  -fo="$OBJ/nt31-REXCFG.res"  >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc REXCFG issue"; }
        wrc -q -r -bt=nt -i=res -i=src/shell -i="$WATCOM/h/nt" -i="$WATCOM/h" \
            res/rexprop.rc -fo="$OBJ/nt31-REXPROP.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc REXPROP issue"; }
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
            op resource="$OBJ/nt31-REXCFG.res" name "$BIN/x86/REXCFG.exe" \
            file {"$OBJ/nt31-rexcfg.obj" "$OBJ/nt31-rexcompat.obj" $co} \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 REXCFG link issue"; }
        [ -f "$BIN/x86/REXCFG.exe" ] && say x86 exe "REXCFG.exe"
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexprop_nt.exp" "$OBJ/nt31-rexprop.obj" 2>/dev/null
        wlink SYS nt_dll op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
            op resource="$OBJ/nt31-REXPROP.res" name "$BIN/x86/REXPROP.dll" \
            file {"$OBJ/nt31-rexprop.obj" "$OBJ/nt31-rexcompat.obj" $co} @"$OBJ/rexprop_nt.exp" \
            library ole32.lib,shell32.lib,comctl32.lib \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 REXPROP link issue"; }
        [ -f "$BIN/x86/REXPROP.dll" ] && say x86 dll "REXPROP.dll"
    fi
}

# --------------------------------------------------------------------------
# REXUNI.DLL : Win9x Unicode (*W) layer. x86 only (9x is 32-bit). Exact export
# names via the generated .def, same scheme as REXSHIM.
# --------------------------------------------------------------------------
build_uni() {
    local dir="src/uni"
    echo "[*] REXUNI  (dll)"
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local o="$OBJ/x86-rexuni.o" o2="$OBJ/x86-rexuni2.o" o3="$OBJ/x86-rexuni3.o" o4="$OBJ/x86-rexuni4.o" o5="$OBJ/x86-rexuni5.o" o6="$OBJ/x86-rexuni6.o" o7="$OBJ/x86-rexuni7.o"
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni.c"  -o "$o"  2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni x86"; }
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni2.c" -o "$o2" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni2 x86"; }
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni3.c" -o "$o3" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni3 x86"; }
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni4.c" -o "$o4" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni4 x86"; }
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni5.c" -o "$o5" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni5 x86"; }
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni6.c" -o "$o6" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni6 x86"; }
        "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/rexuni7.c" -o "$o7" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexuni7 x86"; }
        "$HERE/build/mkdef.sh" "${REX_MINGW32}-nm" "$dir/exports.txt" REXUNI.DLL "$OBJ/REXUNI32.def" "$o" "$o2" "$o3" "$o4" "$o5" "$o6" "$o7"
        "${REX_MINGW32}-gcc" -shared "$o" "$o2" "$o3" "$o4" "$o5" "$o6" "$o7" "$OBJ/REXUNI32.def" $MG_OSVER \
            -o "$MGX86/REXUNI.dll" -lkernel32 -luser32 -ladvapi32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXUNI x86"; }
        say mgx86 dll "REXUNI.dll"
    fi
    # universal x86 Watcom build (used on Windows 9x)
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local w="$OBJ/nt31-rexuni.obj" w2="$OBJ/nt31-rexuni2.obj" w3="$OBJ/nt31-rexuni3.obj" w4="$OBJ/nt31-rexuni4.obj" w5="$OBJ/nt31-rexuni5.obj" w6="$OBJ/nt31-rexuni6.obj" w7="$OBJ/nt31-rexuni7.obj"
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni.c"  -fo="$w"  2>"$OBJ/err" || { rm -f "$w"; cat "$OBJ/err"; fail "wcc rexuni"; }
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni2.c" -fo="$w2" 2>"$OBJ/err" || { rm -f "$w2"; cat "$OBJ/err"; fail "wcc rexuni2"; }
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni3.c" -fo="$w3" 2>"$OBJ/err" || { rm -f "$w3"; cat "$OBJ/err"; fail "wcc rexuni3"; }
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni4.c" -fo="$w4" 2>"$OBJ/err" || { rm -f "$w4"; cat "$OBJ/err"; fail "wcc rexuni4"; }
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni5.c" -fo="$w5" 2>"$OBJ/err" || { rm -f "$w5"; cat "$OBJ/err"; fail "wcc rexuni5"; }
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni6.c" -fo="$w6" 2>"$OBJ/err" || { rm -f "$w6"; cat "$OBJ/err"; fail "wcc rexuni6"; }
        wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/rexuni7.c" -fo="$w7" 2>"$OBJ/err" || { rm -f "$w7"; cat "$OBJ/err"; fail "wcc rexuni7"; }
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexuni_nt.exp" "$w" "$w2" "$w3" "$w4" "$w5" "$w6" "$w7" 2>/dev/null
        wlink SYS nt_dll op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 name "$BIN/x86/REXUNI.dll" file {$w $w2 $w3 $w4 $w5 $w6 $w7} @"$OBJ/rexuni_nt.exp" 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXUNI link issue"
        [ -f "$BIN/x86/REXUNI.dll" ] && say x86 dll "REXUNI.dll"
    fi
}

# --------------------------------------------------------------------------
# test: REXTDRV.EXE, the in-guest validation driver (not shipped in bin/).
# --------------------------------------------------------------------------
build_test() {
    echo "[*] REXTDRV (in-VM test driver)"
    [ "$REX_HAVE_WATCOM" = 1 ] || { echo "  (needs Open Watcom)"; return 0; }
    local co; co=$(common_objs nt31)
    mkdir -p "$OBJ/test"
    wc_cc src/test/rextdrv.c >/dev/null
    wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
        name "$OBJ/test/REXTDRV.exe" file {"$OBJ/nt31-rextdrv.obj" $co} \
        >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "REXTDRV"; }
    say x86 exe "build/obj/test/REXTDRV.exe"
    wc_cc src/test/rexprobe.c >/dev/null
    wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 \
        name "$OBJ/test/REXPROBE.exe" file {"$OBJ/nt31-rexprobe.obj"} \
        >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "REXPROBE"; }
    say x86 exe "build/obj/test/REXPROBE.exe"
    # guest probes: GDI blit timing / row check, visible-region check, control drawing vs. the host's,
    # list view labels
    local t
    # console probes: network (Winsock 1.1), reported Windows version
    for t in nettest vertest winlist fonttest fstest seltest dwtest hitest tltest cptest crtest pitest cltest runwait lctest fptest sdtest rdtest iptest autest shtest whtest actest dktest ldtest lktest initest sctest dptest iltest envtest sftest cwtest dltest nmtest oltest tvtest retest ddtest cbxtest drvtest tabtest hndtest prctest modtest; do
        local cl=""; { [ $t = nettest ] || [ $t = seltest ]; } && cl="library wsock32.lib"; [ $t = tvtest ] && cl="library comctl32.lib"; [ $t = cbxtest ] && cl="library comctl32.lib"; [ $t = tabtest ] && cl="library comctl32.lib"; [ $t = ddtest ] && cl="library ole32.lib library shell32.lib library uuid.lib"
        wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "src/test/$t.c" -fo="$OBJ/nt31-$t.obj" \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc $t"; }
        wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 \
            name "$OBJ/test/$(echo $t | tr a-z A-Z).exe" file {"$OBJ/nt31-$t.obj"} $cl \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "$t"; }
        say x86 exe "build/obj/test/$(echo $t | tr a-z A-Z).exe"
    done
    for t in dibbench vistest uitest lvtest txtest spitest dlgtest tdtest imgtest tbtest gptest; do
        local tl=""; [ $t = lvtest ] && tl="library comctl32.lib"; [ $t = imgtest ] && tl="library comctl32.lib library shell32.lib"; [ $t = tbtest ] && tl="library comctl32.lib"
        wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "src/test/$t.c" -fo="$OBJ/nt31-$t.obj" \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc $t"; }
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
            name "$OBJ/test/$(echo $t | tr a-z A-Z).exe" file {"$OBJ/nt31-$t.obj"} $tl \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "$t"; }
        say x86 exe "build/obj/test/$(echo $t | tr a-z A-Z).exe"
    done
    # lock / condition variable / InitOnce stress test (runs on any host, against REXSHIM.DLL)
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        "${REX_MINGW32}-gcc" -O2 -o "$OBJ/test/REXSYNCT.exe" src/test/rexsynct.c 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexsynct"; }
        say mgx86 exe "build/obj/test/REXSYNCT.exe"
    fi
}

# --------------------------------------------------------------------------
# REXK.SYS - the kernel-mode layer (src/kernel), built by mingw as a native
# image; its own imports are only functions Windows NT 3.1 has.
# --------------------------------------------------------------------------
build_kernel() {
    [ "$REX_HAVE_MINGW32" = 1 ] || { echo "    (skip kernel: no mingw x86)"; return 0; }
    echo "[*] REXK.SYS (kernel layer)"
    local K="$OBJ/kernel"; mkdir -p "$K"
    python3 -I tools/mkrexk.py "$K" >/dev/null || fail "mkrexk"
    "${REX_MINGW32}-dlltool" -k -d src/kernel/rexk_nt31k.def -l "$K/libnt31k.a" || fail "dlltool ntoskrnl"
    "${REX_MINGW32}-dlltool" -k -d src/kernel/rexk_nt31h.def -l "$K/libnt31h.a" || fail "dlltool hal"
    "${REX_MINGW32}-gcc" -O2 -std=gnu99 -I/usr/share/mingw-w64/include/ddk -I"$(dirname "$(${REX_MINGW32}-gcc -print-file-name=include)")/../../../../${REX_MINGW32}/include/ddk" \
        -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -fno-asynchronous-unwind-tables \
        -fno-tree-loop-distribute-patterns -Wall -c src/kernel/rexk.c -o "$K/rexk.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexk.c"; }
    "${REX_MINGW32}-gcc" -O2 -std=gnu99 -I/usr/share/mingw-w64/include/ddk -I"$(dirname "$(${REX_MINGW32}-gcc -print-file-name=include)")/../../../../${REX_MINGW32}/include/ddk" \
        -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -fno-asynchronous-unwind-tables \
        -fno-tree-loop-distribute-patterns -Wall -c src/kernel/rexkx.c -o "$K/rexkx.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexkx.c"; }
    "${REX_MINGW32}-gcc" -c src/kernel/rexka.S -o "$K/rexka.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexka.S"; }
    "${REX_MINGW32}-gcc" -c "$K/rexk_tab.S" -o "$K/rexk_tab.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexk_tab.S"; }
    "${REX_MINGW32}-gcc" -nostdlib -shared -Wl,--subsystem,native:3.10 -Wl,--major-os-version,3 -Wl,--minor-os-version,10 \
        -Wl,--entry,_DriverEntry@8 -Wl,--image-base,0x10000 -Wl,--disable-auto-import -Wl,--enable-stdcall-fixup \
        -o "$BIN/x86/REXK.SYS" "$K/rexk.o" "$K/rexkx.o" "$K/rexka.o" "$K/rexk_tab.o" "$K/rexk.def" "$K/libnt31k.a" "$K/libnt31h.a" -lgcc \
        2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXK.SYS"; }
    python3 -I -c "import pefile,sys; pe=pefile.PE(sys.argv[1]); pe.OPTIONAL_HEADER.CheckSum=pe.generate_checksum(); pe.write(sys.argv[1])" "$BIN/x86/REXK.SYS" \
        || fail "REXK.SYS checksum"
    say x86 sys "REXK.SYS"
    # DRVPROBE.SYS: test driver with XP-era imports (mingw's own NTOSKRNL/HAL libraries)
    "${REX_MINGW32}-gcc" -O2 -std=gnu99 -I/usr/share/mingw-w64/include/ddk -I"$(dirname "$(${REX_MINGW32}-gcc -print-file-name=include)")/../../../../${REX_MINGW32}/include/ddk" \
        -ffreestanding -fno-stack-protector -mno-stack-arg-probe -fno-asynchronous-unwind-tables -Wall -c src/test/drvprobe.c -o "$K/drvprobe.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "drvprobe.c"; }
    mkdir -p "$OBJ/test"
    "${REX_MINGW32}-gcc" -nostdlib -shared -Wl,--subsystem,native -Wl,--entry,_DriverEntry@8 -Wl,--image-base,0x10000 \
        -o "$OBJ/test/DRVPROBE.SYS" "$K/drvprobe.o" -lntoskrnl -lhal -lgcc 2>"$OBJ/err" || { cat "$OBJ/err"; fail "link DRVPROBE.SYS"; }
    python3 -I -c "import pefile,sys; pe=pefile.PE(sys.argv[1]); pe.OPTIONAL_HEADER.CheckSum=pe.generate_checksum(); pe.write(sys.argv[1])" "$OBJ/test/DRVPROBE.SYS" \
        || fail "DRVPROBE.SYS checksum"
    say test sys "DRVPROBE.SYS"
}

COMPONENTS="shim core loader setup shell uni kernel"

case "${1:-all}" in
    clean)  rm -rf "$OBJ" "$BIN/x86" "$MGX86" "$BIN/x64"; echo "cleaned"; exit 0;;
    common) build_common; exit 0;;
    all)    # start from empty output folders so a failed step can never leave a
            # stale binary behind to be shipped
            rm -rf "$BIN/x86" "$BIN/x64" "$MGX86"; mkdir -p "$BIN/x86" "$BIN/x64" "$MGX86"
            rex_toolinfo; build_common; for c in $COMPONENTS; do build_component "$c"; done;;
    test)   build_common; build_test;;
    *)      build_common; build_component "$1";;
esac
echo "[done]"
