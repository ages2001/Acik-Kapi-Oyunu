#!/bin/bash
# Wine in Windows 95 mode, own prefix and display (host only: counts what REXLDR does)
pgrep -f "Xvfb :79" >/dev/null || (Xvfb :79 -screen 0 800x600x24 >/dev/null 2>&1 &)
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/os/wpfx WINEARCH=win32 DISPLAY=:79 WINEDEBUG=${WD:--all} REX_TRACE="$REX_TRACE" nice -n 10 /usr/lib/wine/wine "$@"
