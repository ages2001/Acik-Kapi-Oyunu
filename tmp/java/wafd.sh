#!/bin/bash
cd /tmp/java/afd
exec env -i LANG=C.UTF-8 HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/java/wpfx WINEARCH=win32 DISPLAY=:85 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=;winebrowser.exe=d" /usr/lib/wine/wine "$@" > /tmp/java/wine.log 2>&1 < /dev/null
