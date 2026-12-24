#!/bin/bash
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/wpfx WINEARCH=win32 DISPLAY=:77 WINEDEBUG=-all /usr/lib/wine/wine "$@"
