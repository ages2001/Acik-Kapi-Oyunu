#!/bin/bash
# own Wine prefix and display of the games worker
D=${WDISP:-81}
pgrep -f "Xvfb :$D " >/dev/null || (setsid Xvfb :$D -screen 0 ${WSCR:-1024x768x24} >/dev/null 2>&1 & sleep 1)
[ -S /tmp/games/pulse/native ] && PS="PULSE_SERVER=unix:/tmp/games/pulse/native" || PS=B=1
exec env -i $PS HOME=/tmp/games/whome PATH=/usr/bin:/bin WINEPREFIX=${WPFX:-/tmp/games/wpfx} WINEARCH=win32 DISPLAY=:$D WINEDEBUG=${WINEDEBUG:--all} WINEDLLOVERRIDES="${WOVR}" ${WENV:-A=1} /usr/lib/wine/wine "$@"
