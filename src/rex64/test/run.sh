#!/bin/bash
# run.sh PROGRAM ARGS: a program through REX64.EXE under Wine (own prefix), the trace in /tmp/x64/tr.txt
R="$(cd "$(dirname "$0")/../../.." && pwd)"; rm -f /tmp/x64/tr.txt; [ -z "$TR" ] || E="REX64_TRACE=Z:\\tmp\\x64\\tr.txt REX64_LEVEL=$TR"
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/x64/wp WINEARCH=win32 WINEDEBUG=${WD:--all} $E timeout ${T:-120} /usr/lib/wine/wine $R/bin/x86/REX64.EXE /I "$@"
