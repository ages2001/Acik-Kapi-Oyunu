#!/bin/bash
exec env -i HOME=/tmp/apps/whome PATH=/usr/bin:/bin WINEPREFIX=/tmp/apps/wpfx WINEARCH=win32 DISPLAY=:91 WINEDEBUG=-all /usr/lib/wine/wine "$@"
