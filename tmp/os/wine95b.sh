#!/bin/bash
# as wine95.sh, with Wine's own copies of the runtime DLLs hidden
export WINEDLLOVERRIDES="gdiplus,usp10,msimg32,riched20,msftedit,cabinet,sxs,msi,hlink,atl,atl80,atl100,actxprxy,opengl32,windowscodecs,mscoree,mshtml="
pgrep -f "Xvfb :79" >/dev/null || (Xvfb :79 -screen 0 800x600x24 >/dev/null 2>&1 &)
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/os/wpfx WINEARCH=win32 DISPLAY=:79 WINEDEBUG=${WD:--all} WINEDLLOVERRIDES="$WINEDLLOVERRIDES" REX_TRACE="$REX_TRACE" nice -n 10 /usr/lib/wine/wine "$@"
