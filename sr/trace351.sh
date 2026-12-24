#!/bin/bash
# trace351.sh "D:\APPS\X.EXE" [secs] : run X via REXLDR with REX_TRACE=D:\TRACEP.TXT on NT 3.51, shut down, print the trace
cd /home/claude/vm/C
/home/claude/sr/deploy351.sh >/dev/null || exit 1
O=d351.raw@@$((63*512))
{ printf 'set REX_TRACE=D:\\TRACEP.TXT\r\n'; [ -n "$HANG" ] && printf 'set REX_HANGDUMP=%s\r\n' "$HANG"; printf 'C:\\REXAPPS\\REX\\REXLDR.EXE %s\r\n' "$1"; } > /tmp/RP.BAT
mcopy -o -i $O /tmp/RP.BAT ::/RP.BAT; mdel -i $O ::/TRACEP.TXT 2>/dev/null
rm -f gdb.sock; MEM=1024 /home/claude/sr/run351.sh -drive file=/home/claude/vm/C/d351.raw,format=raw,if=ide,index=1
python3 -c "import time; time.sleep(40)"
Q="python3 /home/claude/sr/qmp.py q.sock"
$Q key ctrl-alt-delete wait 4 type "rex" wait 1 key ret wait 25 key alt-f wait 1 key r wait 2 type 'D:\RP.BAT' wait 1 key ret wait ${2:-120} shot run.png >/dev/null
bash /home/claude/sr/off.sh 20 >/dev/null 2>&1; python3 -c "import time; time.sleep(4)"
pgrep -f vm/C/w351 >/dev/null && { echo "VM still running"; exit 1; }
mtype -i $O ::/TRACEP.TXT | tr -d '\r' > /tmp/trace.txt; wc -l < /tmp/trace.txt
