#!/bin/bash
pgrep -f "Xvfb :79" >/dev/null || (setsid Xvfb :79 -screen 0 800x600x24 >/dev/null 2>&1 &)
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/os/wpfx WINEARCH=win32 DISPLAY=:79 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=" /usr/lib/wine/wine "$@"
