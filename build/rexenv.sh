#!/usr/bin/env bash
# RetroExtender - toolchain environment (Linux cross-build host)
# by the Retro Driver Consortium (initial development: ages2001)
#
# Sourcing this script configures Open Watcom v2 and mingw-w64 so that
# build.sh can produce PE binaries for every supported legacy Windows tier.
#
#   Open Watcom v2  -> Windows NT 3.1 / 3.5 / 3.51 / 4.0, Win32s, Win9x (x86)
#   mingw-w64 i686  -> Windows NT 4.0 / 2000 / XP, Win9x (modern-ish, x86)
#   mingw-w64 x64   -> Windows XP x64 / Server 2003 x64 (x86_64)
#
# This file is intentionally dependency-light so it also works on a developer's
# own machine, not just the CI container.

# --- Open Watcom v2 -----------------------------------------------------------
: "${WATCOM:=/opt/watcom}"
if [ -d "$WATCOM" ]; then
    export WATCOM
    export PATH="$WATCOM/binl64:$WATCOM/binl:$PATH"
    export INCLUDE="$WATCOM/h:$WATCOM/h/nt"
    export EDPATH="$WATCOM/eddat"
    export WIPFC="$WATCOM/wipfc"
    REX_HAVE_WATCOM=1
else
    REX_HAVE_WATCOM=0
fi

# --- mingw-w64 ----------------------------------------------------------------
: "${REX_MINGW32:=i686-w64-mingw32}"
: "${REX_MINGW64:=x86_64-w64-mingw32}"
command -v "${REX_MINGW32}-gcc" >/dev/null 2>&1 && REX_HAVE_MINGW32=1 || REX_HAVE_MINGW32=0
command -v "${REX_MINGW64}-gcc" >/dev/null 2>&1 && REX_HAVE_MINGW64=1 || REX_HAVE_MINGW64=0

# The i686 mingw build of REX itself is a compile check only, nothing of it is
# shipped: CHECK32=1 does it.  REXK.SYS and some test programs are made with
# that compiler alone, so they ask only whether it is there (REX_MINGW32_THERE).  QUICK=1 leaves the x64 build out too (for a test on a
# 32-bit Windows; build everything before a commit).
REX_MINGW32_THERE=$REX_HAVE_MINGW32
[ "${CHECK32:-0}" = 1 ] || REX_HAVE_MINGW32=0
[ "${QUICK:-0}" = 1 ] && REX_HAVE_MINGW64=0
:

export REX_HAVE_WATCOM REX_MINGW32_THERE REX_HAVE_MINGW32 REX_HAVE_MINGW64 REX_MINGW32 REX_MINGW64

rex_toolinfo() {
    echo "RetroExtender toolchain:"
    echo "  Open Watcom   : $([ "$REX_HAVE_WATCOM" = 1 ] && echo "yes ($WATCOM)" || echo "no")"
    echo "  mingw-w64 x86 : $([ "$REX_HAVE_MINGW32" = 1 ] && echo "yes (${REX_MINGW32})" || echo "no")"
    echo "  mingw-w64 x64 : $([ "$REX_HAVE_MINGW64" = 1 ] && echo "yes (${REX_MINGW64})" || echo "no")"
}
