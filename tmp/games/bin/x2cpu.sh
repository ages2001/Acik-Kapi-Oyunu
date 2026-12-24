#!/bin/bash
# x2cpu.sh rex|wine NAME [SECS] : the XXL 2 demo's level under Wine: processor time per picture (from /proc), a screenshot w/NAME.png
/tmp/games/bin/wkill.sh >/dev/null 2>&1; source /tmp/games/bin/v.sh
(T=260 EXE="explorer /desktop=x2,1024x768 XXL2DEMO.exe" setsid /tmp/games/bin/x2w.sh $1 1 >/dev/null 2>&1 &)
python3 -c "import time; time.sleep(10)"; timeout 200 python3 /tmp/games/bin/x2auto.py ${T1:-105} wine 1 >/dev/null 2>&1
P=$(pgrep -f "GameModule.elb|GAMEMO~1" | head -5 | while read p; do [ -r /proc/$p/environ ] && tr '\0' '\n' </proc/$p/environ 2>/dev/null | grep -q /tmp/games/wpfx && echo $p; done | tail -1)
fr() { grep "frames in" /tmp/games/w/x2tr.txt | sed 's/.*REXDX \([0-9]*\) frames.*/\1/' | awk '{s+=$1} END {print s+0}'; }
ut() { awk '{print $14+$15}' /proc/$P/stat; }
S=${3:-20}
for k in 1 2 3; do f0=$(fr); u0=$(ut); python3 -c "import time; time.sleep($S)"; f1=$(fr); u1=$(ut); echo "$2: $((f1-f0)) pictures, $((u1-u0)) ticks of 10 ms -> $(python3 -c "print('%.0f ms a picture' % (10.0*($u1-$u0)/max($f1-$f0,1)))")   $(grep 'frames in' /tmp/games/w/x2tr.txt | tail -1 | sed 's/.*; per frame: //' | cut -c1-90)"; done
DISPLAY=:81 import -window root /tmp/games/w/$2.png
