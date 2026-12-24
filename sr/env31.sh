#!/bin/bash
# env31.sh "SET X=Y" "D:\A31\X.EXE" [secs]: NT 3.1 run of a batch file setting a variable first (D:\RE.BAT), VM keeps running
cd /home/claude/vm/C
/home/claude/sr/deploy31.sh >/dev/null || exit 1
O=d351.raw@@$((63*512))
{ printf '%s\r\n' "$1"; printf 'C:\\REXAPPS\\REX\\REXLDR.EXE %s\r\n' "$2"; } > /tmp/RE.BAT
mcopy -o -i $O /tmp/RE.BAT ::/RE.BAT
DISK=w31.raw MEM=512 /home/claude/sr/run351.sh -drive file=/home/claude/vm/C/d351.raw,format=raw,if=ide,index=1
python3 -c "import time; time.sleep(45)"
Q="python3 /home/claude/sr/qmp.py q.sock"
$Q key ctrl-alt-delete wait 5 type "rex" wait 1 key ret wait 25 key alt-f wait 1 key r wait 2 type 'D:\RE.BAT' wait 1 key ret wait ${3:-90} shot run.png >/dev/null
