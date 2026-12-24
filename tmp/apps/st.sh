#!/bin/bash
# st.sh D:\DIR\PROG.EXE [ARGS] : start through T.BAT, wait for a NEW start of its process in the trace, then for the screen to rest.
# Gives up after 48 s when the trace does not grow at all (Program Manager was not in front).
source /tmp/apps/env.sh; P="$1"; B=$(basename "${P//\\//}")
tr() { $V get D:/APPS/TR.TXT /tmp/apps/x/tr.now >/dev/null 2>&1 || : > /tmp/apps/x/tr.now; }
last() { grep -ai "process start .*$B" /tmp/apps/x/tr.now 2>/dev/null | tail -1 | sed 's/^\[\([0-9]*\) .*/\1/'; }
rm -f /tmp/apps/x/tr.now; tr; L=$(last); L=${L:-0}; S0=$(stat -c %s /tmp/apps/x/tr.now); $V run "D:\\APPS\\T.BAT $*"
for i in $(seq 1 ${MAXT:-60}); do python3 -c "import time; time.sleep(4)"; tr; N=$(last); N=${N:-0}
  [ "$N" != "$L" ] && [ "$N" -gt 0 ] && { $V settle ${REST:-5} 90 >/dev/null; $V shot /tmp/apps/s.png >/dev/null; echo "started after $((i*4)) s"; exit 0; }
  [ $i = 12 ] && [ "$(stat -c %s /tmp/apps/x/tr.now)" = "$S0" ] && break
done; $V shot /tmp/apps/s.png >/dev/null; echo "NOT started"; exit 1
