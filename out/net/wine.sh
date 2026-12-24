#!/bin/bash
# wine in a prefix and on a display of this worker's own (reference and quick functional tests)
pgrep -f "Xvfb :88 " >/dev/null || { Xvfb :88 -screen 0 1024x768x24 >/dev/null 2>&1 & sleep 1; }
exec env -i HOME=/root PATH=/usr/bin:/bin WINEPREFIX=/tmp/net/wpfx WINEARCH=win32 DISPLAY=:88 WINEDEBUG=${WINEDEBUG:--all} REX_TRACE="$REX_TRACE" REX_NETTRACE="$REX_NETTRACE" /usr/lib/wine/wine "$@"
