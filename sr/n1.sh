#!/bin/bash
# n1.sh BAT SETTLE MAX : off, boot deploy, run BAT, settle, shot n1.png, trace tail
source /home/claude/out/me/env.sh; cd $REPO; python3 -I tools/verify_build.py | tail -1 | grep -q "all required" || { echo "verify_build fails"; exit 1; }; cd $VM; $V q key ret >/dev/null; $V off; $V rm D:/TR.TXT 2>/dev/null; timeout 250 $V boot deploy ${GDB:+gdb}
[ -n "$GDB" ] && { (timeout ${GT:-400} gdb -q -batch -x /home/claude/sr/ntg.py > /tmp/ntgdbg.log 2>&1 &); python3 -c "import time; time.sleep(5)"; }
$V run "$1"; $V change 60; $V settle ${2:-20} ${3:-240}; $V shot n1.png
$V get D:/TR.TXT | awk -F'] ' '{print $2}' | grep -v "long name\|TLS\|patched\|patches again\|ActCtx\|commctrl\| err: \|own file read" | tail -${N:-25} | cut -c1-200
