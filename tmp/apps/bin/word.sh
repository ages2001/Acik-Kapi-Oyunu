#!/bin/bash
# word.sh [BAT] : reboot the office VM with the tree's REX and start an Office program (its batch in /tmp/office/bat)
source /home/claude/out/office/env.sh; b=${1:-WORDT}
$V state | grep -q running && $V off
MEM=384 $V boot deploy gdb | tail -1; $V fl /tmp/office/bat/$b.BAT; $V run "A:\\$b.BAT"; $V change 100; $V settle ${S:-15} ${M:-240}
