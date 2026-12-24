#!/bin/bash
pgrep -f 'Xvfb :78' >/dev/null || (Xvfb :78 -screen 0 1024x768x24 >/dev/null 2>&1 &)
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/apps/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=${WINEDEBUG:--all} REX_TRACE=$REX_TRACE nice -n 10 /usr/lib/wine/wine "$@"
