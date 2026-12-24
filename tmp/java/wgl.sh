#!/bin/bash
# wgl.sh PROGRAM ARGS : under my Wine with the OPENGL32.DLL that lies beside the program ($E: more environment)
cd /tmp/java/glt
exec env -i LANG=C.UTF-8 HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/java/wpfx WINEARCH=win32 DISPLAY=:85 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=;winebrowser.exe=d;opengl32=n" $E /usr/lib/wine/wine "$@" > /tmp/java/wine.log 2>&1 < /dev/null
