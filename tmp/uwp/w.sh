#!/bin/bash
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/uwp/wpfx WINEARCH=win32 DISPLAY=${WD:-:77} WINEDEBUG=${WDBG:--all} WINEDLLOVERRIDES="mscoree=;mshtml=;$WOV" /usr/lib/wine/wine "$@"
