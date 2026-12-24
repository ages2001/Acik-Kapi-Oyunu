#!/bin/bash
# pr.sh PROBE.EXE SECS [args] : a console probe on the running guest of $VM, plain; output on stdout.  REX=1: through REXLDR.COM
[ -n "$VM" ] || { echo "source an env.sh"; exit 1; }; V="python3 /home/claude/sr/vm.py"; b=$(basename $1); s=${2:-15}
if [ -n "$REX" ]; then printf '@echo off\r\nmd C:\\PRB\r\ncopy A:\\%s C:\\PRB\r\nC:\r\ncd \\PRB\r\ndel OUT.TXT\r\nset REX_TRACE=C:\\PRB\\TR.TXT\r\nC:\\REXAPPS\\REX\\REXLDR.COM C:\\PRB\\%s %s > C:\\PRB\\OUT.TXT\r\ncopy C:\\PRB\\OUT.TXT A:\\OUT.TXT\r\ncopy C:\\PRB\\TR.TXT A:\\TR.TXT\r\necho end > A:\\END.TXT\r\nexit\r\n' "$b" "$b" "$3" > /tmp/apps/PR.BAT
else printf '@echo off\r\nA:\\%s %s > C:\\OUT.TXT\r\ncopy C:\\OUT.TXT A:\\OUT.TXT\r\necho end > A:\\END.TXT\r\nexit\r\n' "$b" "$3" > /tmp/apps/PR.BAT; fi
$V fl $1 $EXTRAF /tmp/apps/PR.BAT; $V ${HOW:-run} 'A:\PR.BAT'; t0=$(date +%s)
while [ $(( $(date +%s) - t0 )) -lt $s ]; do python3 -c "import time; time.sleep(2)"; $V flget END.TXT 2>/dev/null | grep -q end && break; done; python3 -c "import time; time.sleep(1)"; $V flget OUT.TXT
