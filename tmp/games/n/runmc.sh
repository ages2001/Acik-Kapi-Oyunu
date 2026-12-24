#!/bin/bash
# runmc.sh MEM [deploy] : the Java VM anew, Minecraft 1.16.5 started
source /home/claude/out/java/env.sh; m=$1; shift
python3 /home/claude/sr/qmp.py $VM/q.sock quit 2>/dev/null; python3 -c "import time; time.sleep(3)"
if [ "$1" = deploy ]; then $V deploy; for f in $REPO/runtime/gl3/*.dll; do mcopy -o -i $VM/w31.raw@@32256 $f ::/REXAPPS/REX/ROSRT/; done; fi
rm -f /tmp/java/snd.wav; MEM=$m TBSIZE=256 EXTRA="$SND $NIC" $V boot net nologon; python3 /tmp/java/logon2.py > /tmp/games/n/logon.log
$V q key esc wait 4; $V shot /tmp/games/n/j1.png
$V run "D:\\JT\\${BAT:-MC4}.BAT"
