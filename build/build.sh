#!/usr/bin/env bash
# RetroExtender - cross build orchestrator
# by the Retro Driver Consortium (initial development: ages2001)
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
DLE="op start='_RexDllStart@12' file $OBJ/nt31-dllend.obj"   # ... and the entry of the DLLs (src/common/dllend.c)
# mingw i686 builds are compile checks only: they need MSVCRT.DLL, which
# Windows 95 RTM and NT 3.x lack.  The shipped x86 set is the Open Watcom one.
MGX86="$OBJ/mgx86"
BIN="$HERE/bin"
INC="-Iinclude -Isrc/common -Ibuild/obj"      # (build/obj: rexprep.h)
mkdir -p "$OBJ" "$BIN/x86" "$MGX86" "$BIN/x64"
python3 -I tools/prepno.py "$OBJ/rexprep.h" || { echo "ERROR: prepno.py" >&2; exit 1; }
python3 -I tools/mkovr.py "$OBJ/rexovr.h" || { echo "ERROR: mkovr.py" >&2; exit 1; }
[ "$REX_HAVE_MINGW32" = 1 ] || rm -f "$OBJ"/x86-*.o        # (checkconv.py reads them: no stale ones)

COMMON_SRC="src/common/rexos.c src/common/rexini.c src/common/rexstr.c src/common/rexlog.c"

say()  { printf '  %-10s %-8s %s\n' "$1" "$2" "$3"; }
fail() { echo "ERROR: $*" >&2; exit 1; }

# --------------------------------------------------------------------------
# mingw helpers
# --------------------------------------------------------------------------
JOBS="${JOBS:-2}"
# compile only what changed (build/stale.py: the source, a header it includes,
# or the flags), JOBS at a time.  "build.sh clean" builds everything again.
mg_cc() { # tier cc srcs... -> echoes objs
    local tier="$1" cc="$2"; shift 2
    local fl="-O2 -std=gnu89 ${MGFL:-} $INC" todo          # (MGFL: other compiler flags)
    todo="$(python3 -I build/stale.py "$OBJ" "$tier" o "$cc $fl" "$@")" || fail "stale.py"
    if [ -n "$todo" ]; then
        printf '%s\n' $todo | OBJ="$OBJ" TIER="$tier" CC1="$cc" FL="$fl" xargs -P "$JOBS" -I{} bash -c '
            b="$(basename "{}" .c)"; o="$OBJ/$TIER-$b.o"
            if ! $CC1 -c $FL "{}" -o "$o" 2>"$o.err"; then rm -f "$o"; cat "$o.err" >&2; exit 255; fi; rm -f "$o.err"' \
            || fail "compile ($tier)"
    fi
    local out="" s
    for s in "$@"; do out="$out $OBJ/$tier-$(basename "${s%.c}").o"; done
    echo "$out"
}

# subsystem version stamp for old Windows
MG_OSVER="-Wl,--major-os-version,4 -Wl,--minor-os-version,0 -Wl,--major-subsystem-version,4 -Wl,--minor-subsystem-version,0"

# --------------------------------------------------------------------------
# Open Watcom helpers (NT 3.x)
# --------------------------------------------------------------------------
wc_cc() { # srcs... -> echoes objs          (WCFL: other compiler flags)
    local fl="${WCFL:--bt=nt -q -s -sg -w2 -oaxt} $INC" todo
    todo="$(python3 -I build/stale.py "$OBJ" nt31 obj "$fl" "$@")" || fail "stale.py"
    if [ -n "$todo" ]; then
        printf '%s\n' $todo | OBJ="$OBJ" FL="$fl" xargs -P "$JOBS" -I{} bash -c '
            b="$(basename "{}" .c)"; o="$OBJ/nt31-$b.obj"
            if ! wcc386 $FL -I"$WATCOM/h" -I"$WATCOM/h/nt" "{}" -fo="$o" >"$o.err" 2>&1; then rm -f "$o"; cat "$o.err" >&2; exit 255; fi; rm -f "$o.err"' \
            || fail "wcc"
    fi
    local out="" s
    for s in "$@"; do out="$out $OBJ/nt31-$(basename "${s%.c}").obj"; done
    echo "$out"
}

# --------------------------------------------------------------------------
# Build the common static pieces (just object lists reused by components)
# --------------------------------------------------------------------------
build_common() {
    echo "[*] common runtime"
    # src/loader/rexknm.h, the kernel functions REXK has: before REXLDR is compiled with it (it was made with REXK.SYS,
    # later, and a new function was known to the loader of the next build only)
    [ -f tools/mkrexk.py ] && { mkdir -p "$OBJ/rexknm"; python3 -I tools/mkrexk.py "$OBJ/rexknm" >/dev/null || fail "mkrexk"; }
    [ "$REX_HAVE_MINGW32" = 1 ] && { mg_cc x86 "${REX_MINGW32}-gcc" $COMMON_SRC >/dev/null; say mgx86 cc "rexcommon"; }
    [ "$REX_HAVE_MINGW64" = 1 ] && { mg_cc x64 "${REX_MINGW64}-gcc" $COMMON_SRC >/dev/null; say x64 cc "rexcommon"; }
    [ "$REX_HAVE_WATCOM"  = 1 ] && { wc_cc $COMMON_SRC >/dev/null; say x86 cc "rexcommon"; }
    # the stack prober every Open Watcom binary links (src/common/rexgro.c)
    [ "$REX_HAVE_WATCOM"  = 1 ] && { wcc386 -bt=nt -q -s -sg src/common/rexgro.c -fo="$GRO" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc rexgro"; }; }
    # the entry of the DLLs (src/common/dllend.c): the runtime library is not asked to tidy up in a process that ends
    [ "$REX_HAVE_WATCOM"  = 1 ] && { wcc386 -bt=nt -q -s src/common/dllend.c -fo="$OBJ/nt31-dllend.obj" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "wcc dllend"; }; }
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
    if [ "$name" = dx ]; then build_dx; return; fi
    if [ "$name" = winrt ]; then build_winrt; return; fi
    if [ "$name" = rex64 ]; then build_rex64; return; fi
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
            wlink SYS nt_dll $DLE op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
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
# ver_rc NAME EXT "Description" [file.rc] : a resource script with the version
# information of NAME.EXT (and what file.rc holds); prints its path.
# --------------------------------------------------------------------------
ver_rc() {
    local f="$OBJ/ver-$1.rc" v t=0x1L; v="$(sed -n 's/^#define REX_VER_STR *"\(.*\)".*/\1/p' include/rex.h)"; local n="${v%%-*}"          # (numbers only: 1.0 of 1.0-prerelease2)
    [ "$2" = DLL ] && t=0x2L
    { echo "#include <winver.h>"; [ -n "${4:-}" ] && echo "#include \"$4\""
      cat <<EOF
1 VERSIONINFO
FILEVERSION ${n//./,},0,0
PRODUCTVERSION ${n//./,},0,0
FILEOS 0x4L
FILETYPE $t
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904b0"
    BEGIN
      VALUE "CompanyName",      "Retro Driver Consortium"
      VALUE "FileDescription",  "$3"
      VALUE "FileVersion",      "$v"
      VALUE "InternalName",     "$1"
      VALUE "OriginalFilename", "$1.$2"
      VALUE "ProductName",      "RetroExtender"
      VALUE "ProductVersion",   "$v"
      VALUE "LegalCopyright",   "Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
EOF
    } > "$f"; echo "$f"
}
# ver_res NAME EXT "Description" [file.rc] : the same as a .res for wlink / a .o for mingw (REXV=32 or 64)
ver_res() {
    local f; f="$(ver_rc "$@")"
    if [ -n "${REXV:-}" ]; then
        local w="${REX_MINGW32}-windres"; [ "$REXV" = 64 ] && w="${REX_MINGW64}-windres"
        "$w" -I res -I src/shell -I src/winrt "$f" -O coff -o "$OBJ/ver$REXV-$1.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "windres $1"; }
        echo "$OBJ/ver$REXV-$1.o"
    else
        wrc -q -r -bt=nt -i=res -i=src/shell -i=src/winrt -i="$OBJ" -i="$WATCOM/h/nt" -i="$WATCOM/h" "$f" -fo="$OBJ/ver-$1.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err" >&2; fail "wrc $1"; }
        echo "$OBJ/ver-$1.res"
    fi
}

# --------------------------------------------------------------------------
# REXSHIM is special: its exports are generated into a .def from the compiled
# object so the DLL exports the exact Win32 names applications import.
# --------------------------------------------------------------------------
build_shim() {
    local dir="src/shim" srcs
    # every source of the folder, in batch order (shimapi, shimapi2, ... shimgen2)
    srcs="$(ls $dir/*.c | sort -V | tr '\n' ' ')"
    echo "[*] REXSHIM  (dll)"
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local o; o="$(MGFL="-DREXSHIM_SRC" mg_cc x86 "${REX_MINGW32}-gcc" $srcs)" || exit 1
        local rr; rr="$(REXV=32 ver_res REXSHIM DLL "RetroExtender: functions of later Windows versions" rexshim.rc)" || exit 1
        "$HERE/build/mkdef.sh" "${REX_MINGW32}-nm" "$dir/exports.txt" REXSHIM.DLL "$OBJ/REXSHIM32.def" $o
        "${REX_MINGW32}-gcc" -shared $o "$OBJ/REXSHIM32.def" $MG_OSVER \
            "$rr" -o "$MGX86/REXSHIM.dll" -lkernel32 -luser32 -ladvapi32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXSHIM x86"; }
        say mgx86 dll "REXSHIM.dll"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local o; o="$(MGFL="-DREXSHIM_SRC" mg_cc x64 "${REX_MINGW64}-gcc" $srcs)" || exit 1
        local rr; rr="$(REXV=64 ver_res REXSHIM DLL "RetroExtender: functions of later Windows versions" rexshim.rc)" || exit 1
        "$HERE/build/mkdef.sh" "${REX_MINGW64}-nm" "$dir/exports.txt" REXSHIM.DLL "$OBJ/REXSHIM64.def" $o
        "${REX_MINGW64}-gcc" -shared $o "$OBJ/REXSHIM64.def" \
            "$rr" -o "$BIN/x64/REXSHIM.dll" -lkernel32 -luser32 -ladvapi32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXSHIM x64"; }
        say x64 dll "REXSHIM.dll"
    fi
    # ---- NT 3.1 : Open Watcom, exact exports via wdis-derived EXPORT list ----
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local w; w="$(WCFL="-bt=nt -q -s -sg -dREXSHIM_SRC" wc_cc $srcs)" || exit 1
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexshim_nt.exp" $w 2>/dev/null
        local rr; rr="$(ver_res REXSHIM DLL "RetroExtender: functions of later Windows versions" rexshim.rc)" || exit 1
        rm -f "$BIN/x86/REXSHIM.dll"
        wlink SYS nt_dll $DLE op quiet op offset=0x3C000000 op map="$OBJ/REXSHIM.map" op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$rr" name "$BIN/x86/REXSHIM.dll" \
            file {$w} @"$OBJ/rexshim_nt.exp" \
            2>"$OBJ/err" >>"$OBJ/err" || { cat "$OBJ/err"; fail "nt31 REXSHIM link issue"; }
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
        "${REX_MINGW32}-gcc" -O2 -std=gnu89 $INC "$dir/rexpe.c" "$dir/rexpatch.c" "$(REXV=32 ver_res REXPATCH EXE "RetroExtender: import patcher")" \
            -o "$MGX86/REXPATCH.exe" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPATCH x86"; }
        say mgx86 exe "REXPATCH.exe"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        "${REX_MINGW64}-gcc" -O2 -std=gnu89 $INC "$dir/rexpe.c" "$dir/rexpatch.c" "$(REXV=64 ver_res REXPATCH EXE "RetroExtender: import patcher")" \
            -o "$BIN/x64/REXPATCH.exe" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPATCH x64"; }
        say x64 exe "REXPATCH.exe"
    fi
    # ---- REXCORE.DLL : mingw x86/x64 ----
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        local co; co=$(common_objs x86)
        mg_cc x86 "${REX_MINGW32}-gcc" "$dir/rexcore.c" >/dev/null
        "${REX_MINGW32}-gcc" -shared -Wl,--kill-at "$OBJ/x86-rexcore.o" $co "$(REXV=32 ver_res REXCORE DLL "RetroExtender: run-time layer")" $MG_OSVER \
            -o "$MGX86/REXCORE.dll" -lkernel32 -luser32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCORE x86"; }
        say mgx86 dll "REXCORE.dll"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local co; co=$(common_objs x64)
        mg_cc x64 "${REX_MINGW64}-gcc" "$dir/rexcore.c" >/dev/null
        "${REX_MINGW64}-gcc" -shared -Wl,--kill-at "$OBJ/x64-rexcore.o" $co "$(REXV=64 ver_res REXCORE DLL "RetroExtender: run-time layer")" \
            -o "$BIN/x64/REXCORE.dll" -lkernel32 -luser32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCORE x64"; }
        say x64 dll "REXCORE.dll"
    fi
    # ---- NT 3.x : Open Watcom (REXPATCH console + REXCORE dll) ----
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local co; co=$(common_objs nt31)
        wc_cc "$dir/rexpe.c" "$dir/rexpatch.c" >/dev/null
        wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 op resource="$(ver_res REXPATCH EXE "RetroExtender: import patcher")" name "$BIN/x86/REXPATCH.exe" \
            file {"$OBJ/nt31-rexpe.obj" "$OBJ/nt31-rexpatch.obj"} \
            2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXPATCH link issue"
        [ -f "$BIN/x86/REXPATCH.exe" ] && say x86 exe "REXPATCH.exe"
        # REXCORE for NT 3.1: exact exports via the wdis-derived EXPORT list.
        wc_cc "$dir/rexcore.c" >/dev/null
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexcore_nt.exp" "$OBJ/nt31-rexcore.obj" 2>/dev/null
        wlink SYS nt_dll $DLE op quiet op offset=0x3C400000 op map="$OBJ/REXCORE.map" op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$(ver_res REXCORE DLL "RetroExtender: run-time layer")" name "$BIN/x86/REXCORE.dll" \
            file {"$OBJ/nt31-rexcore.obj" $co} @"$OBJ/rexcore_nt.exp" \
            2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXCORE link issue"
        [ -f "$BIN/x86/REXCORE.dll" ] && say x86 dll "REXCORE.dll"
    fi
}

# --------------------------------------------------------------------------
# setup directory yields REXSETUP.EXE and REXUNINS.EXE (share rexshort.c).
# --------------------------------------------------------------------------
# REXLDR.COM: REXLDR as a console program, what a command prompt starts for "REXLDR" (src/loader/rexldrc.c).
# The same code as REXLDR.EXE, so it is made with it: one of them with an older number (tools/prepno.py)
# and every program is prepared again whenever the other one runs (seen on NT 3.1)
build_ldrcom() {
    [ "$REX_HAVE_WATCOM" = 1 ] || return 0
    local co m; co=$(common_objs nt31)
    for m in rexcom rexpkg rexsys rexwatch rexis5; do [ -f "$OBJ/nt31-$m.obj" ] || wc_cc "src/loader/$m.c" >/dev/null; done
    wc_cc "src/loader/rexldrc.c" "src/core/rexpe.c" "src/setup/rexshort.c" >/dev/null
    wrc -q -r -bt=nt -i=res -i="$WATCOM/h/nt" -i="$WATCOM/h" res/rexldr.rc -fo="$OBJ/nt31-REXLDRC.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc REXLDR.COM"; }
    rm -f "$BIN/x86/REXLDR.com"
    wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 op resource="$OBJ/nt31-REXLDRC.res" name "$BIN/x86/REXLDR.com" \
        file {"$OBJ/nt31-rexldrc.obj" "$OBJ/nt31-rexcom.obj" "$OBJ/nt31-rexpkg.obj" "$OBJ/nt31-rexsys.obj" "$OBJ/nt31-rexwatch.obj" "$OBJ/nt31-rexis5.obj" "$OBJ/nt31-rexpe.obj" "$OBJ/nt31-rexshort.obj" $co} 2>"$OBJ/err" >>"$OBJ/err" || { cat "$OBJ/err"; fail "nt31 REXLDR.COM link issue"; }
    [ -f "$BIN/x86/REXLDR.com" ] && say x86 exe "REXLDR.com"
}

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
        # ... with the Control Panel stand-in as its resource 1 (src/cpl/rexcpl.c); its data section is called .rex, as in every prepared file
        wcc386 -bt=nt -q -s -w2 -oaxt -zl -zls $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" src/cpl/rexcpl.c -fo="$OBJ/nt31-rexcpl.obj" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 rexcpl compile issue"; }
        printf '%s\n' "format windows nt dll initinstance terminstance" "runtime windows=3.10" "op quiet" "op osversion=3.10" "libpath %WATCOM%/lib386/nt" "op nodefaultlibs" "op start='_DllMain@12'" "name '$OBJ/REXCPL.DLL'" "file '$OBJ/nt31-rexcpl.obj'" "library kernel32.lib,user32.lib" \
            "export CPlApplet='_CPlApplet@16'" "export RexCplStandIn='_RexCplStandIn@0'" > "$OBJ/rexcpl.lnk"
        wlink @"$OBJ/rexcpl.lnk" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 REXCPL link issue"; }
        python3 -I tools/cplsect.py "$OBJ/REXCPL.DLL" || fail "REXCPL sections"
        cp "$(ver_res REXRUND EXE "RetroExtender: RUNDLL32 for Windows NT 3.x" rexrund.rc)" "$OBJ/nt31-REXRUND.res" || fail "nt31 wrc REXRUND"
        wlink SYS nt_win op quiet op osversion=3.10 runtime windows=3.10 op resource="$OBJ/nt31-REXRUND.res" name "$BIN/x86/REXRUND.exe" \
            file {"$OBJ/nt31-rexrund.obj"} 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXRUND link issue"
        python3 -I tools/mark40.py "$BIN/x86/REXRUND.exe" || fail "REXRUND mark"
        [ -f "$BIN/x86/REXRUND.exe" ] && say x86 exe "REXRUND.exe"
        build_ldrcom
        # REXNONE.EXE: shown for a tool of a later Windows (src/shim/shimapi140.c)
        wc_cc "src/loader/rexnone.c" >/dev/null; wc_cc "src/loader/rexpty.c" >/dev/null      # (and the host of pseudo consoles)
        wrc -q -r -bt=nt -i=res -i="$WATCOM/h/nt" -i="$WATCOM/h" res/rexnone.rc -fo="$OBJ/nt31-REXNONE.res" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 wrc REXNONE"; }
        wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 op resource="$OBJ/nt31-REXNONE.res" name "$BIN/x86/REXNONE.exe" \
            file {"$OBJ/nt31-rexnone.obj" "$OBJ/nt31-rexpty.obj"} library user32.lib 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXNONE link issue"
        [ -f "$BIN/x86/REXNONE.exe" ] && say x86 exe "REXNONE.exe"
        # HH.EXE: compiled HTML help files (src/loader/rexhh.c)
        wc_cc "src/loader/rexhh.c" >/dev/null
        cp "$(ver_res HH EXE "RetroExtender: HTML Help" rexhh.rc)" "$OBJ/nt31-HH.res" || fail "nt31 wrc HH"
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$OBJ/nt31-HH.res" name "$BIN/x86/HH.exe" \
            file {"$OBJ/nt31-rexhh.obj"} library user32.lib 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 HH link issue"
        [ -f "$BIN/x86/HH.exe" ] && say x86 exe "HH.exe"
        # NTFS2FAT.EXE: an NTFS volume becomes FAT, with a verified copy in between (src/ntfs2fat); needs nothing of REX
        WCFL="-bt=nt -q -s -sg -w2 -oaxt -Isrc/ntfs2fat -Isrc/shim" wc_cc "src/ntfs2fat/ntfs2fat.c" "src/ntfs2fat/n2ffat.c" >/dev/null
        cp "$(ver_res NTFS2FAT EXE "RetroExtender: NTFS to FAT converter (TEST)" ntfs2fat.rc)" "$OBJ/nt31-NTFS2FAT.res" || fail "nt31 wrc NTFS2FAT"
        wlink SYS nt op quiet op osversion=3.10 runtime console=3.10 op resource="$OBJ/nt31-NTFS2FAT.res" name "$BIN/x86/NTFS2FAT.exe" \
            file {"$OBJ/nt31-ntfs2fat.obj" "$OBJ/nt31-n2ffat.obj"} library user32.lib,advapi32.lib 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 NTFS2FAT link issue"
        [ -f "$BIN/x86/NTFS2FAT.exe" ] && say x86 exe "NTFS2FAT.exe"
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
        cp "$(REXV=32 ver_res REXCFG EXE "RetroExtender: Compatibility" rexcfg.rc)" "$OBJ/x86-REXCFG.res.o" || fail "windres REXCFG x86"
        cp "$(REXV=32 ver_res REXPROP DLL "RetroExtender: Compatibility page of a file's properties" rexprop.rc)" "$OBJ/x86-REXPROP.res.o" || fail "windres REXPROP x86"
        "${REX_MINGW32}-gcc" -mwindows "$OBJ/x86-rexcfg.o" "$OBJ/x86-rexcompat.o" $co "$OBJ/x86-REXCFG.res.o" $MG_OSVER -o "$MGX86/REXCFG.exe" -luser32 -lkernel32 -lgdi32 -lcomctl32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCFG x86"; }
        say mgx86 exe "REXCFG.exe"
        "${REX_MINGW32}-gcc" -shared -Wl,--kill-at "$OBJ/x86-rexprop.o" "$OBJ/x86-rexcompat.o" $co "$OBJ/x86-REXPROP.res.o" $MG_OSVER -o "$MGX86/REXPROP.dll" -lole32 -luuid -lshell32 -lcomctl32 -luser32 -lgdi32 -ladvapi32 -lkernel32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPROP x86"; }
        say mgx86 dll "REXPROP.dll"
    fi
    if [ "$REX_HAVE_MINGW64" = 1 ]; then
        local co; co=$(common_objs x64)
        mg_cc x64 "${REX_MINGW64}-gcc" "$dir/rexcompat.c" "$dir/rexcfg.c" "$dir/rexprop.c" >/dev/null
        cp "$(REXV=64 ver_res REXCFG EXE "RetroExtender: Compatibility" rexcfg.rc)" "$OBJ/x64-REXCFG.res.o" || fail "windres REXCFG x64"
        cp "$(REXV=64 ver_res REXPROP DLL "RetroExtender: Compatibility page of a file's properties" rexprop.rc)" "$OBJ/x64-REXPROP.res.o" || fail "windres REXPROP x64"
        "${REX_MINGW64}-gcc" -mwindows "$OBJ/x64-rexcfg.o" "$OBJ/x64-rexcompat.o" $co "$OBJ/x64-REXCFG.res.o" -o "$BIN/x64/REXCFG.exe" -luser32 -lkernel32 -lgdi32 -lcomctl32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXCFG x64"; }
        say x64 exe "REXCFG.exe"
        "${REX_MINGW64}-gcc" -shared -Wl,--kill-at "$OBJ/x64-rexprop.o" "$OBJ/x64-rexcompat.o" $co "$OBJ/x64-REXPROP.res.o" -o "$BIN/x64/REXPROP.dll" -lole32 -luuid -lshell32 -lcomctl32 -luser32 -lgdi32 -ladvapi32 -lkernel32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "REXPROP x64"; }
        say x64 dll "REXPROP.dll"
    fi
    # ---- universal x86 (NT 3.1 -> XP, 9x): Open Watcom, static CRT --------
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        local co; co=$(common_objs nt31)
        wc_cc "$dir/rexcompat.c" "$dir/rexcfg.c" "$dir/rexprop.c" >/dev/null
        cp "$(ver_res REXCFG EXE "RetroExtender: Compatibility" rexcfg.rc)" "$OBJ/nt31-REXCFG.res" || fail "nt31 wrc REXCFG"
        cp "$(ver_res REXPROP DLL "RetroExtender: Compatibility page of a file's properties" rexprop.rc)" "$OBJ/nt31-REXPROP.res" || fail "nt31 wrc REXPROP"
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
            op resource="$OBJ/nt31-REXCFG.res" name "$BIN/x86/REXCFG.exe" \
            file {"$OBJ/nt31-rexcfg.obj" "$OBJ/nt31-rexcompat.obj" $co} \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "nt31 REXCFG link issue"; }
        [ -f "$BIN/x86/REXCFG.exe" ] && say x86 exe "REXCFG.exe"
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexprop_nt.exp" "$OBJ/nt31-rexprop.obj" 2>/dev/null
        wlink SYS nt_dll $DLE op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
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
    local dir="src/uni" s o=() w=()
    echo "[*] REXUNI  (dll)"
    python3 "$HERE/tools/mkuniapi.py"
    local src="rexuni rexuni2 rexuni3 rexuni4 rexuni5 rexuni6 rexuni7 rexuni8 rexuni9 rexuni10 rexuni11 rexuni12"
    if [ "$REX_HAVE_MINGW32" = 1 ]; then
        for s in $src; do
            "${REX_MINGW32}-gcc" -c -O2 -std=gnu89 $INC "$dir/$s.c" -o "$OBJ/x86-$s.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "$s x86"; }
            o+=("$OBJ/x86-$s.o")
        done
        "$HERE/build/mkdef.sh" "${REX_MINGW32}-nm" "$dir/exports.txt" REXUNI.DLL "$OBJ/REXUNI32.def" "${o[@]}"
        "${REX_MINGW32}-gcc" -shared "${o[@]}" "$OBJ/REXUNI32.def" $MG_OSVER \
            -o "$MGX86/REXUNI.dll" -lkernel32 -luser32 -ladvapi32 -lgdi32 \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "link REXUNI x86"; }
        say mgx86 dll "REXUNI.dll"
    fi
    # universal x86 Watcom build (used on Windows 9x)
    if [ "$REX_HAVE_WATCOM" = 1 ]; then
        for s in $src; do
            wcc386 -bt=nt -q -s -sg $INC -I"$WATCOM/h" -I"$WATCOM/h/nt" "$dir/$s.c" -fo="$OBJ/nt31-$s.obj" 2>"$OBJ/err" || { rm -f "$OBJ/nt31-$s.obj"; cat "$OBJ/err"; fail "wcc $s"; }
            w+=("$OBJ/nt31-$s.obj")
        done
        bash "$HERE/build/mkexp_wc.sh" "$dir/exports.txt" "$OBJ/rexuni_nt.exp" "${w[@]}" 2>/dev/null
        wlink SYS nt_dll $DLE op quiet op offset=0x3C500000 op map="$OBJ/REXUNI.map" op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$(ver_res REXUNI DLL "RetroExtender: Unicode functions for Windows 95, 98 and ME")" name "$BIN/x86/REXUNI.dll" file {${w[@]}} @"$OBJ/rexuni_nt.exp" 2>"$OBJ/err" >>"$OBJ/err" || fail "nt31 REXUNI link issue"
        [ -f "$BIN/x86/REXUNI.dll" ] && say x86 dll "REXUNI.dll"
    fi
}

# --------------------------------------------------------------------------
# REXDX.DLL : DirectX for systems without it (src/dx). x86 only, Open Watcom.
# Optimised for speed (inner loops); register calling convention inside.
# --------------------------------------------------------------------------
build_dx() {
    [ "$REX_HAVE_WATCOM" = 1 ] || return 0
    echo "[*] REXDX  (dll)"
    # Direct3D 11's headers: mingw-w64's (Open Watcom has none), alone in a folder, without the rest of mingw's
    local h; mkdir -p "$OBJ/dx11h"
    for h in d3d11.h d3d11_1.h d3dcommon.h dxgi.h dxgi1_2.h dxgi1_3.h dxgitype.h dxgiformat.h dxgicommon.h d3d11sdklayers.h; do cmp -s "/usr/share/mingw-w64/include/$h" "$OBJ/dx11h/$h" || cp "/usr/share/mingw-w64/include/$h" "$OBJ/dx11h/$h" || fail "mingw-w64's $h is missing"; done
    for h in d3d10_1.h d3d10misc.h d3d10shader.h d3d10effect.h d3d10_1shader.h; do [ -f "$OBJ/dx11h/$h" ] || : > "$OBJ/dx11h/$h"; done
    local w; w="$(WCFL="-bt=nt -q -s -sg -w3 -wcd=202 -wcd=303 -zp8 -5r -fp5 -fpi87 -otexan -Isrc/dx -I$WATCOM/h/nt/directx -Ibuild/obj/dx11h" wc_cc $(ls src/dx/*.c | tr '\n' ' '))" || exit 1
    # the counting part of shaders 2.0 and 3.0: GCC, once with SSE2 and once for the FPU of a 486
    local sm="-O3 -ffreestanding -fno-asynchronous-unwind-tables -fno-ident -fno-math-errno -fno-trapping-math -fno-signed-zeros -fno-strict-aliasing -fno-builtin -Wall -Wno-unused -Wno-misleading-indentation"
    if [ ! -f "$OBJ/smsse.obj" ] || [ src/dx/sm/smcore.c -nt "$OBJ/smsse.obj" ] || [ src/dx/sm/smcore.h -nt "$OBJ/smsse.obj" ]; then
        i686-w64-mingw32-gcc $sm -march=pentium3 -msse2 -mfpmath=sse '-DSM(x)=sse_##x' -c src/dx/sm/smcore.c -o "$OBJ/smsse.obj" || exit 1
        i686-w64-mingw32-gcc $sm -march=pentium -mno-sse '-DSM(x)=x87_##x' -c src/dx/sm/smcore.c -o "$OBJ/smx87.obj" || exit 1
    fi
    bash "$HERE/build/mkexp_wc.sh" src/dx/exports.txt "$OBJ/rexdx_nt.exp" $w 2>/dev/null
    rm -f "$BIN/x86/REXDX.dll"
    wlink SYS nt_dll $DLE op quiet op offset=0x3C600000 op map="$OBJ/REXDX.map" op osversion=3.10 file "$GRO" runtime windows=3.10 op resource="$(ver_res REXDX DLL "RetroExtender: DirectX for systems without it")" name "$BIN/x86/REXDX.dll" file {$w "$OBJ/smsse.obj" "$OBJ/smx87.obj"} @"$OBJ/rexdx_nt.exp" library $WATCOM/lib386/nt/directx/dxguid.lib,uuid.lib,winmm.lib \
        2>"$OBJ/err" >>"$OBJ/err" || { cat "$OBJ/err"; fail "REXDX link issue"; }
    [ -f "$BIN/x86/REXDX.dll" ] && say x86 dll "REXDX.dll"
}

# --------------------------------------------------------------------------
# REXWRT.DLL : the Windows Runtime's classes for packaged programs (src/winrt).
# x86 only, Open Watcom.  Its tables: src/winrt/wrtmeta.bin (tools/mkwinrt.py).
# --------------------------------------------------------------------------
build_winrt() {
    [ "$REX_HAVE_WATCOM" = 1 ] || return 0
    echo "[*] REXWRT  (dll)"
    local w; w="$(WCFL="-bt=nt -q -s -sg -w3 -wcd=202 -wcd=303 -zp8 -4s -fpi87 -otexan" wc_cc $(ls src/winrt/*.c | tr '\n' ' '))" || exit 1
    cp "$(ver_res REXWRT DLL "RetroExtender: Windows Runtime classes" rexwrt.rc)" "$OBJ/nt31-REXWRT.res" || fail "nt31 wrc REXWRT"
    bash "$HERE/build/mkexp_wc.sh" src/winrt/exports.txt "$OBJ/rexwrt_nt.exp" $w 2>/dev/null
    rm -f "$BIN/x86/REXWRT.dll"
    wlink SYS nt_dll $DLE op quiet op offset=0x3C800000 op map="$OBJ/REXWRT.map" op statics op osversion=3.10 op resource="$OBJ/nt31-REXWRT.res" file "$GRO" runtime windows=3.10 name "$BIN/x86/REXWRT.dll" file {$w} @"$OBJ/rexwrt_nt.exp" library winmm.lib \
        2>"$OBJ/err" >>"$OBJ/err" || { cat "$OBJ/err"; fail "REXWRT link issue"; }
    [ -f "$BIN/x86/REXWRT.dll" ] && say x86 dll "REXWRT.dll"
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
    # DirectX from any DLL: pictures through Direct3D 9 (compare two runs with tools/dxcmp.py),
    # sounds through DirectSound (measure the recording with tools/sndcmp.py), the way to the screen
    for t in d9test d9play shdtest sh8test d8test dstest fxtest shwtest ddwtest ditest; do
        wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" -I"$WATCOM/h/nt/directx" "src/test/$t.c" -fo="$OBJ/nt31-$t.obj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc $t"; }
        wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 name "$OBJ/test/$(echo $t | tr a-z A-Z).exe" file {"$OBJ/nt31-$t.obj"} library "$WATCOM/lib386/nt/directx/dxguid.lib" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "$t"; }
        say x86 exe "build/obj/test/$(echo $t | tr a-z A-Z).exe"
    done
    # a film played as a game does it (DirectShow)
    wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" -I"$WATCOM/h/nt/directx" src/test/grtest.c -fo="$OBJ/nt31-grtest.obj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc grtest"; }
    wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 name "$OBJ/test/GRTEST.exe" file {"$OBJ/nt31-grtest.obj"} library ole32.lib library strmiids.lib library uuid.lib >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "grtest"; }
    say x86 exe "build/obj/test/GRTEST.exe"
    # a Windows Media file read as a game does it that plays the player's own music
    wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" src/test/wmtest.c -fo="$OBJ/nt31-wmtest.obj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc wmtest"; }
    wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 name "$OBJ/test/WMTEST.exe" file {"$OBJ/nt31-wmtest.obj"} library ole32.lib library winmm.lib \
        import "'_WMCreateSyncReader@12'" "'WMVCORE.DLL'.WMCreateSyncReader" import "'_WMCreateReader@12'" "'WMVCORE.DLL'.WMCreateReader" >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "wmtest"; }
    say x86 exe "build/obj/test/WMTEST.exe"
    # films and sounds by Video for Windows, MCI and the ACM
    wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" src/test/vfwtest.c -fo="$OBJ/nt31-vfwtest.obj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc vfwtest"; }
    wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 name "$OBJ/test/VFWTEST.exe" file {"$OBJ/nt31-vfwtest.obj"} library vfw32.lib library msacm32.lib library winmm.lib library advapi32.lib >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "vfwtest"; }
    say x86 exe "build/obj/test/VFWTEST.exe"
    wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" src/test/mcitest.c -fo="$OBJ/nt31-mcitest.obj" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc mcitest"; }
    wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 name "$OBJ/test/MCITEST.exe" file {"$OBJ/nt31-mcitest.obj"} library winmm.lib >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "mcitest"; }
    say x86 exe "build/obj/test/MCITEST.exe"
    # guest probes: GDI blit timing / row check, visible-region check, control drawing vs. the host's,
    # list view labels
    local t
    # console probes: network (Winsock 1.1), reported Windows version
    # (src/test/probes.lst: a name and the import libraries it wants on each line)
    local cl l
    for t in $(sed '/^#/d;s/ .*//' src/test/probes.lst); do
        cl=""; for l in $(sed -n "s/^$t  *//p" src/test/probes.lst); do cl="$cl library $l"; done
        wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "src/test/$t.c" -fo="$OBJ/nt31-$t.obj" \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc $t"; }
        wlink SYS nt op quiet op osversion=3.10 file "$GRO" runtime console=3.10 \
            name "$OBJ/test/$(echo $t | tr a-z A-Z).exe" file {"$OBJ/nt31-$t.obj"} $cl \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "$t"; }
        [ ! -f "src/test/$t.rc" ] || (cd src/test && wrc -q -bt=nt -fo="$OBJ/nt31-$t.res" "$t.rc" "$OBJ/test/$(echo $t | tr a-z A-Z).exe") || fail "wrc $t"
        say x86 exe "build/obj/test/$(echo $t | tr a-z A-Z).exe"
    done
    for t in dibbench vistest uitest lvtest txtest spitest dlgtest tdtest imgtest tbtest gptest unitest fdtest pstest; do
        local tl=""; [ $t = lvtest ] && tl="library comctl32.lib"; [ $t = imgtest ] && tl="library comctl32.lib library shell32.lib"; [ $t = tbtest ] && tl="library comctl32.lib"
        wcc386 -bt=nt -q -s -sg -w2 -oaxt -bm -I"$WATCOM/h" -I"$WATCOM/h/nt" "src/test/$t.c" -fo="$OBJ/nt31-$t.obj" \
            2>"$OBJ/err" || { cat "$OBJ/err"; fail "wcc $t"; }
        wlink SYS nt_win op quiet op osversion=3.10 file "$GRO" runtime windows=3.10 \
            name "$OBJ/test/$(echo $t | tr a-z A-Z).exe" file {"$OBJ/nt31-$t.obj"} $tl \
            >"$OBJ/err" 2>&1 || { cat "$OBJ/err"; fail "$t"; }
        say x86 exe "build/obj/test/$(echo $t | tr a-z A-Z).exe"
    done
    # lock / condition variable / InitOnce stress test (runs on any host, against REXSHIM.DLL)
    if [ "$REX_MINGW32_THERE" = 1 ]; then
        "${REX_MINGW32}-gcc" -O2 -o "$OBJ/test/REXSYNCT.exe" src/test/rexsynct.c 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexsynct"; }
        say mgx86 exe "build/obj/test/REXSYNCT.exe"
        # what an OPENGL32.DLL does: drawn, read back and compared (tools/mkgl.sh builds RetroExtender's)
        "${REX_MINGW32}-gcc" -O2 -march=i586 -mwindows -static-libgcc -s -Wl,--subsystem,windows:3.10 -o "$OBJ/test/GLTEST.exe" src/test/gltest.c -lopengl32 -lgdi32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "gltest"; }
        say mgx86 exe "build/obj/test/GLTEST.exe"
        "${REX_MINGW32}-gcc" -O2 -march=i586 -mwindows -static-libgcc -s -Wl,--subsystem,windows:3.10 -o "$OBJ/test/GLCMP.exe" src/test/glcmp.c -lopengl32 -lgdi32 2>"$OBJ/err" || { cat "$OBJ/err"; fail "glcmp"; }
        say mgx86 exe "build/obj/test/GLCMP.exe"
        # faults a thread must survive with every register, the XMM ones too
        "${REX_MINGW32}-gcc" -O1 -march=pentium -fno-omit-frame-pointer -static-libgcc -s -Wl,--subsystem,console:3.10 -o "$OBJ/test/POLLT.exe" src/test/pollt.c 2>"$OBJ/err" || { cat "$OBJ/err"; fail "pollt"; }
        say mgx86 exe "build/obj/test/POLLT.exe"
    fi
}

# --------------------------------------------------------------------------
# REXK.SYS - the kernel-mode layer (src/kernel), built by mingw as a native
# image; its own imports are only functions Windows NT 3.1 has.
# --------------------------------------------------------------------------
build_kernel() {
    [ "$REX_MINGW32_THERE" = 1 ] || { echo "    (skip kernel: no mingw x86)"; return 0; }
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
    "${REX_MINGW32}-gcc" -O2 -std=gnu99 -I/usr/share/mingw-w64/include/ddk -I"$(dirname "$(${REX_MINGW32}-gcc -print-file-name=include)")/../../../../${REX_MINGW32}/include/ddk" \
        -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -fno-asynchronous-unwind-tables \
        -fno-tree-loop-distribute-patterns -Wall -c src/kernel/rexksp.c -o "$K/rexksp.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexksp.c"; }
    "${REX_MINGW32}-gcc" -c src/kernel/rexka.S -o "$K/rexka.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexka.S"; }
    "${REX_MINGW32}-gcc" -c "$K/rexk_tab.S" -o "$K/rexk_tab.o" 2>"$OBJ/err" || { cat "$OBJ/err"; fail "rexk_tab.S"; }
    "${REX_MINGW32}-gcc" -nostdlib -shared -Wl,--subsystem,native:3.10 -Wl,--major-os-version,3 -Wl,--minor-os-version,10 \
        -Wl,--entry,_DriverEntry@8 -Wl,--image-base,0x10000 -Wl,--disable-auto-import -Wl,--enable-stdcall-fixup \
        -o "$BIN/x86/REXK.SYS" "$K/rexk.o" "$K/rexkx.o" "$K/rexksp.o" "$K/rexka.o" "$K/rexk_tab.o" "$K/rexk.def" "$K/libnt31k.a" "$K/libnt31h.a" -lgcc \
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

# --------------------------------------------------------------------------
# REX64 - x64 programs on 32-bit Windows (src/rex64, docs/REX64.md): REX64.EXE, REX64W.EXE, REX64.SYS and
# bin/x86/SYSTEM64/.  The DLLs made from Wine's sources come from runtime/rex64 (tools/mkrex64.sh)
# --------------------------------------------------------------------------
build_rex64() {
    { [ "$REX_MINGW32_THERE" = 1 ] && command -v "${REX_MINGW64:-x86_64-w64-mingw32}-gcc" >/dev/null && command -v nasm >/dev/null; } || { echo "    (skip rex64: it needs mingw for x86 and x64, and nasm)"; return 0; }
    echo "[*] REX64 (x64 programs on 32-bit Windows)"
    rm -rf "$BIN/x86/SYSTEM64"
    bash src/rex64/build64.sh >"$OBJ/err" 2>&1 || { tail -40 "$OBJ/err"; fail "REX64"; }
    say x86 exe "REX64.EXE"; say x86 exe "REX64W.EXE"; say x86 sys "REX64.SYS"
    say x86 dll "SYSTEM64 ($(ls "$BIN/x86/SYSTEM64" | wc -l) files)"
    [ -s "$BIN/x86/SYSTEM64/UCRTBASE.DLL" ] || fail "runtime/rex64 is not complete (tools/mkrex64.sh)"
}

COMPONENTS="shim core loader setup shell uni kernel dx winrt rex64"

case "${1:-all}" in
    clean)  rm -rf "$OBJ" "$BIN/x86" "$MGX86" "$BIN/x64"; echo "cleaned"; exit 0;;
    common) build_common; exit 0;;
    all)    # start from empty output folders so a failed step can never leave a
            # stale binary behind to be shipped
            # (QUICK=1 does not build the x64 files: they stay)
            rm -rf "$BIN/x86" "$MGX86"; [ "${QUICK:-0}" = 1 ] || rm -rf "$BIN/x64"; mkdir -p "$BIN/x86" "$BIN/x64" "$MGX86"
            rex_toolinfo; build_common; for c in $COMPONENTS; do build_component "$c"; done;;
    test)   build_common; build_test;;
    *)      build_common; build_component "$1"; [ "$1" != loader ] || build_ldrcom;;
esac
echo "[done]"
