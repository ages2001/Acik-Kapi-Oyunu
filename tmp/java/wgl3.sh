#!/bin/bash
# wgl3.sh PROGRAM ARGS : under my Wine with the Mesa 24 that lies beside the program
cd /tmp/java/gl3w
exec env -i LANG=C.UTF-8 HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/java/wpfx WINEARCH=win32 DISPLAY=:85 WINEDEBUG=-all GALLIUM_DRIVER=softpipe WINEDLLOVERRIDES="mscoree,mshtml=;winebrowser.exe=d;opengl32=n" $E /usr/lib/wine/wine "$@" > /tmp/java/wine.log 2>&1 < /dev/null
