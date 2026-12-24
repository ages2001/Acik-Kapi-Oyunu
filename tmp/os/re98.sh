#!/bin/bash
# re98.sh : 98 restarted with the whole new build, old copies beside the programs removed
source /home/claude/out/os/env98.sh; cd /tmp/os
($V off | tail -1; [ "$($V state)" = off ] || $V kill | tail -1; $V boot deploy | tail -1); $V fl $PWD/DELN.BAT $PWD/T98.BAT; $V run 'command /c A:\DELN.BAT' >/dev/null; sleep 4
