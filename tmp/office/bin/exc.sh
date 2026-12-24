#!/bin/bash
# exc.sh PROGPART SECONDS 'command' : start ntg.py (exceptions) and then the command in Program Manager; prints the log
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"
/tmp/office/bin/dbgstop.sh >/dev/null 2>&1; rm -f $VM/ntg.out
(MODE=${MODE:-exc} PN=$1 timeout $2 gdb -q -batch -x ${NTG:-/tmp/office/bin/ntg.py} >/dev/null 2>&1 &)
python3 -c "import time; time.sleep(4)"
$V2 run "$3"
