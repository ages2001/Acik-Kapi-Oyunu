#!/bin/bash
# trace31.sh "D:\A31\X.EXE" [secs] : NT 3.1 run with REX_TRACE=D:\TRACEP.TXT, shut down, trace in /tmp/trace.txt
cd /home/claude/vm/C
/home/claude/sr/deploy31.sh >/dev/null || exit 1
O=d351.raw@@$((63*512))
{ printf 'set REX_TRACE=D:\\TRACEP.TXT\r\n'; [ -n "$MSG" ] && printf 'set REX_MSGTRACE=1\r\n'; printf 'C:\\REXAPPS\\REX\\REXLDR.EXE %s\r\n' "$1"; } > /tmp/RP.BAT
mcopy -o -i $O /tmp/RP.BAT ::/RP.BAT; mdel -i $O ::/TRACEP.TXT 2>/dev/null
rm -f gdb.sock; DISK=w31.raw MEM=512 /home/claude/sr/run351.sh -drive file=/home/claude/vm/C/d351.raw,format=raw,if=ide,index=1
python3 -c "import time; time.sleep(45)"
Q="python3 /home/claude/sr/qmp.py q.sock"
$Q key ctrl-alt-delete wait 5 type "rex" wait 1 key ret wait 25 key alt-f wait 1 key r wait 2 type 'D:\RP.BAT' wait 1 key ret wait ${2:-120} shot run.png >/dev/null
bash /home/claude/sr/off.sh 20 >/dev/null 2>&1; python3 -c "import time; time.sleep(4)"
pgrep -f vm/C/w >/dev/null && { echo "VM still running"; exit 1; }
mtype -i $O ::/TRACEP.TXT | tr -d '\r' > /tmp/trace.txt; wc -l < /tmp/trace.txt
