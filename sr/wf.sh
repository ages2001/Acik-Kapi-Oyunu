#!/bin/bash
# wf.sh BAT SECS [PN] : off, deploy, boot, run BAT under ntg exc, shots
source /home/claude/out/me/env.sh; cd $VM; $V off; $V rm D:/NETT/TR.TXT 2>/dev/null; [ -n "$PRE" ] && eval "$PRE"
$V boot deploy gdb; [ -n "$3" ] && { (MODE=${MODE:-exc} PN=$3 timeout $(($2+60)) gdb -q -batch -x /home/claude/sr/ntg.py > /tmp/ntgdbg.log 2>&1 &); python3 -c "import time; time.sleep(4)"; }
$V run "$1"; $V change 60; python3 -c "import time; time.sleep($2)"; $V shot wf.png >/dev/null
[ -n "$3" ] && grep -v "modules" ntg.out | cut -c1-${W:-400} | tail -${N:-12}
$V get D:/NETT/TR.TXT | awk -F'] ' '{print $2}' | grep -v "long name\|TLS\|patched\|patches again" | tail -${N:-12} | cut -c1-200
