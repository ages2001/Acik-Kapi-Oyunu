#!/bin/bash
# the java worker's own Wine: prefix /tmp/java/wpfx, display :88 (:85 is another worker's by now)
exec env -i LANG=C.UTF-8 HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/java/wpfx WINEARCH=win32 DISPLAY=:88 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=;winebrowser.exe=d" /usr/lib/wine/wine "$@"
