#!/bin/bash
# winex.sh [VAR=VALUE ...] PROGRAM [ARGS] : Wine in my own prefix, with extra variables
set -u
v=(); while [[ "${1:-}" == *=* ]]; do v+=("$1"); shift; done
exec env -i HOME=/tmp/apps/whome PATH=/usr/bin:/bin WINEPREFIX=/tmp/apps/wpfx WINEARCH=win32 DISPLAY=:91 WINEDEBUG=-all "${v[@]}" nice -n 10 /usr/lib/wine/wine "$@"
