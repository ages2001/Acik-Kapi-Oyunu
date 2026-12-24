#!/bin/bash
# cyc.sh COMMAND WAIT OUTFILE - quick build of the main repository, VM N off, deploy, boot, run COMMAND, wait, show D:\OUTFILE and a picture
export WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH
cd /home/claude/RetroExtender && if [ -z "$NOBUILD" ]; then QUICK=1 timeout 400 nice -n -5 bash build/build.sh all > /tmp/qb.log 2>&1 || { grep -i "error" /tmp/qb.log | head; exit 1; }; fi
source /home/claude/out/me/env.sh; cd $VM
if [ -z "$NODEPLOY" ]; then timeout 250 $V off | tail -1; $V deploy 2>&1 | tail -1; $V rm "D:/$3" 2>/dev/null; MEM=${MEM:-384} setsid nohup $V boot ${BOOTARGS} > boot.log 2>&1 < /dev/null & 
cd $VM; [ -z "$NODEPLOY" ] && { python3 -c "import time; time.sleep(4)"; for i in $(seq 1 100); do grep -q "desktop\|no logon" boot.log && break; python3 -c "import time; time.sleep(3)"; done; cat boot.log; }; fi
$V run "$1"; python3 -c "import time,sys; time.sleep(int('$2'))"; $V get "D:/$3" | cut -c1-3000 | head -${LINES_:-40}; $V shot n.png; date +%T
