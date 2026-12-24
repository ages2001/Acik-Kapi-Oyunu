#!/bin/bash
# wn.sh ENV=VAL ... -- program args : Wine with extra variables
ev=(); while [ "$1" != "--" ]; do ev+=("$1"); shift; done; shift
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/uwp/wpfx WINEARCH=win32 DISPLAY=:77 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree=;mshtml=" "${ev[@]}" /usr/lib/wine/wine "$@"
