#!/bin/bash
# ditwine.sh rex|wine PART... : DITEST under Wine with keys and mouse from xdotool
O=/tmp/games/di/$1; cd /tmp/games/t; cp /home/claude/wt/games/build/obj/test/DITEST.exe DITEST.EXE; cp /home/claude/wt/games/bin/x86/REXDX.dll REXDX.DLL; L=REXDX.DLL; [ $1 = wine ] && L=DINPUT.DLL; shift
export DISPLAY=:81
(timeout 100 /tmp/games/bin/wine.sh DITEST.EXE "Z:$(echo $O | tr / '\\')" $L "$@" >/dev/null 2>&1 &)
python3 -c "import time; time.sleep(4)"
for p in "$@"; do [ $p = 6 ] && continue
  xdotool mousemove 200 200; for k in a Shift_L Left KP_4 Return Right; do xdotool keydown $k; python3 -c "import time; time.sleep(0.06)"; xdotool keyup $k; done
  xdotool mousemove 260 230; python3 -c "import time; time.sleep(0.1)"; xdotool click 1; xdotool mousemove 240 210; xdotool key b; xdotool key Escape; python3 -c "import time; time.sleep(0.6)"
done
python3 -c "import time; time.sleep(3)"; cat $O/DI.TXT
