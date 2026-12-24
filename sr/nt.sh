#!/bin/bash
# nt.sh WAIT : restart the VM with a fresh deploy and run D:\NETT\NH.BAT (trace to TR.TXT)
cd /home/claude/vm/C; D=d351.raw@@$((63*512))
timeout 200 bash /home/claude/sr/off.sh 20 >/dev/null 2>&1; python3 -c "import time; time.sleep(5)"
pgrep -f "vm/C/w" >/dev/null && { timeout 20 python3 /home/claude/sr/qmp.py q.sock quit; python3 -c "import time; time.sleep(3)"; }
pgrep -f "vm/C/w" >/dev/null && exit 1
mdel -i $D ::/NETT/TR.TXT 2>/dev/null; mdel -i $D ::/NETT/HELLO.TXT 2>/dev/null
[ -n "$PRE" ] && eval "$PRE"
EXTRA="-gdb unix:/home/claude/vm/C/gdb.sock,server,nowait" DEPLOY=1 SHOT=s12.png timeout 400 /home/claude/sr/boot31.sh >/dev/null
[ -n "$GDB" ] && { (timeout $(($1 + 40)) gdb -q -batch -x $GDB > /tmp/ntg.log 2>&1 &); python3 -c "import time; time.sleep(6)"; }
timeout 500 python3 /home/claude/sr/qmp.py q.sock key alt-f wait 1 key r wait 2 type "${BAT:-D:\\NETT\\NH.BAT}" wait 1 key ret wait $1 shot n1.png >/dev/null
mtype -i $D ::/NETT/TR.TXT | awk -F'] ' '{print $2}' | cut -c1-200 | tail -${LINES_:-50}
mtype -i $D ::/NETT/HELLO.TXT
