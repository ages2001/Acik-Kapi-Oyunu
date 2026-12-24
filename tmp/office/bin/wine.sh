#!/bin/bash
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/office/wpfx WINEARCH=win32 DISPLAY=:78 WINEDEBUG=${WD:--all} WINEDLLOVERRIDES="${WO:-mscoree=d;mshtml=d;winemenubuilder.exe=d;winebrowser.exe=d}" /usr/lib/wine/wine "$@"
