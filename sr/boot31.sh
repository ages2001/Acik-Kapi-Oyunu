#!/bin/bash
# stop the VM if running, boot the NT 3.1 test VM with D:, log on ("rex"), dismiss the SCM box
cd /home/claude/vm/C; Q="python3 /home/claude/sr/qmp.py q.sock"
if pgrep -f "vm/C/w" >/dev/null; then bash /home/claude/sr/off.sh 20 >/dev/null 2>&1; python3 -c "import time; time.sleep(5)"; pgrep -f "vm/C/w" >/dev/null && { $Q quit; python3 -c "import time; time.sleep(3)"; }; fi
[ "$DEPLOY" = 1 ] && bash /home/claude/sr/deploy31.sh >/dev/null 2>&1
DISK=w31.raw MEM=512 /home/claude/sr/run351.sh -drive file=/home/claude/vm/C/d351.raw,format=raw,if=ide,index=1 $EXTRA
python3 -c "import time; time.sleep(${BOOTWAIT:-120})"
$Q key ctrl-alt-delete wait 5 type "rex" wait 1 key ret wait 50 shot ${SHOT:-boot.png} >/dev/null
