#!/bin/bash
# try31.sh "D:\A31\X.EXE" [secs] : boot NT 3.1 (w31.raw) with d351.raw as D:, log on, run via REXLDR, screenshot run.png; VM keeps running
cd /home/claude/vm/C; Q="python3 /home/claude/sr/qmp.py q.sock"
rm -f gdb.sock; DISK=w31.raw MEM=512 /home/claude/sr/run351.sh -drive file=/home/claude/vm/C/d351.raw,format=raw,if=ide,index=1 ${GDB:+-gdb unix:/home/claude/vm/C/gdb.sock,server,nowait}
python3 -c "import time; time.sleep(45)"
$Q key ctrl-alt-delete wait 5 type "rex" wait 1 key ret wait 25 key alt-f wait 1 key r wait 2 type "C:\\REXAPPS\\REX\\REXLDR.EXE $1" wait 1 >/dev/null; [ -n "$GDB" ] && { (EXE=$GDB timeout 1200 gdb -q -batch -x /home/claude/sr/${GDBPY:-term31g.py} > /tmp/gdbt.log 2>&1 &); python3 -c "import time; time.sleep(8)"; }; $Q key ret wait ${2:-60} shot run.png >/dev/null
