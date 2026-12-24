#!/bin/bash
# the java worker's own Wine: prefix /tmp/java/wpfx, display :85
exec env -i LANG=C.UTF-8 HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/java/wpfx WINEARCH=win32 DISPLAY=:85 WINEDEBUG=-all WINEDLLOVERRIDES="mscoree,mshtml=;winebrowser.exe=d;riched20=n" /usr/lib/wine/wine "$@"
