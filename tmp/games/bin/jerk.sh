#!/bin/bash
# jerk.sh NAME SECS : stops and continues my own program NAME (in my Wine prefix) again and again, so that it falls behind
e=$(( $(date +%s) + $2 ))
while [ $(date +%s) -lt $e ]; do
  for p in $(pgrep -f "^./$1"); do [ "$(tr '\0' '\n' < /proc/$p/environ 2>/dev/null | grep -c 'WINEPREFIX=/tmp/games/wpfx')" = 1 ] && P="$p"; done
  [ -n "$P" ] && { kill -STOP $P; python3 -c "import time; time.sleep(0.35)"; kill -CONT $P; }
  python3 -c "import time; time.sleep(0.25)"
done
