#!/bin/bash
# nppreset.sh: (VM off) put Notepad++'s original exe back so REXLDR prepares it again
cd /home/claude/vm/C
if pgrep -f "vm/C/w351" >/dev/null; then echo running; exit 1; fi
O=w351.raw@@$((63*512))
mcopy -o -i $O /tmp/npporig.exe "::/PROGRA~1/NOTEPA~1/NOTEPA~1.EXE" && echo reset
