#!/bin/bash
# g2setup.sh WINVER : the GTA 2 demo's setup under Wine as that Windows version, up to the page after the copying
export DISPLAY=:81; pkill -f "_INS"; pkill -f "Setup.exe"
/tmp/games/bin/wine.sh winecfg -v $1 >/dev/null 2>&1
cd /tmp/games/g2d/sfx/Disk1; (setsid /tmp/games/bin/wine.sh Setup.exe >/tmp/games/w/setup.log 2>&1 &)
S() { python3 -c "import time; time.sleep($1)"; }
for i in 1 2 3 4 5 6 7 8 9 10 11 12; do S 2; W=$(xdotool search --onlyvisible --name "^Welcome$" | head -1); [ -n "$W" ] && break; done
S 1; xdotool windowfocus $W; S 1; xdotool key alt+n; S 2; xdotool key alt+n; S 2; xdotool mousemove 607 530 click 1; S ${2:-10}; /tmp/games/bin/wshot.sh
