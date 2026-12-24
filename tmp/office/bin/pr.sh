#!/bin/bash
# pr.sh PROBE.EXE [SECS] [args] : a console probe on the running guest (floppy), output through A:\OUT.TXT
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"; b=$(basename $1); s=${2:-15}
printf '@echo off\r\nA:\\%s %s > C:\\TEMP\\OUT.TXT 2>&1\r\ncopy C:\\TEMP\\OUT.TXT A:\\OUT.TXT\r\n' "$b" "$3" > /tmp/office/PR.BAT
$V2 fl $1 $EXTRAF /tmp/office/PR.BAT; $V2 ${HOW:-run} 'A:\PR.BAT'; python3 -c "import time; time.sleep($s)"; $V2 flget OUT.TXT
