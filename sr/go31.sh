#!/bin/bash
# go31.sh "COMMAND" [seconds] : boot the NT 3.1 work disk (+ d31.raw as D:), log on, run COMMAND, wait; KEEP=1 leaves it running
Q="python3 /home/claude/sr/qmp.py /home/claude/vm/C/q.sock"
DISK=w31.raw MEM=${MEM:-512} /home/claude/sr/run351.sh -drive file=/home/claude/vm/C/d31.raw,format=raw,if=ide,index=1 $XARGS; python3 -c "import time; time.sleep(${BOOT:-40})"
$Q key ctrl-alt-delete wait 5 type "rex" wait 1 key ret wait ${LOGON:-25} key alt-f wait 1 key r wait 2 type "$1" wait 1 key ret wait ${2:-25} shot /home/claude/vm/C/run.png
[ -n "$KEEP" ] && exit 0
$Q key ctrl-alt-delete wait 5 key alt-s wait 3 key ret wait 15 shot /home/claude/vm/C/off.png quit
