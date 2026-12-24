#!/bin/bash
# go351.sh "COMMAND" [seconds] : boot the NT 3.51 work disk, log on, run COMMAND from Program Manager, wait, shut down
Q="python3 /home/claude/sr/qmp.py /home/claude/vm/C/q.sock"
/home/claude/sr/run351.sh $XARGS; python3 -c "import time; time.sleep(${BOOT:-30})"
$Q key ctrl-alt-delete wait 4 type "rex" wait 1 key ret wait ${LOGON:-20} key alt-f wait 1 key r wait 2 type "$1" wait 1 key ret wait ${2:-25} shot /home/claude/vm/C/run.png
[ -n "$KEEP" ] && exit 0
$Q key ctrl-alt-delete wait 4 key alt-s wait 3 key ret wait 15 shot /home/claude/vm/C/off.png quit
