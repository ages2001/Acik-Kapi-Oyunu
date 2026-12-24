#!/bin/bash
# games.sh ENVFILE PRE DIR VMDIR [GAME...] : XP's / 2000's games through REX, a few moves each; pictures /tmp/os/g-PRE-GAME.png
source $1; PRE=$2; D=$3; VMD=$4; shift 4; W=${W:-10}; C=${CLK:-rclick}
R='C:\REXAPPS\REX\REXLDR.EXE '; cd /tmp/os
q() { $V q "$@" >/dev/null 2>&1; }; s() { $V shot /tmp/os/g-$PRE-$1.png >/dev/null; }
drag() { if [ $C = rclick ]; then timeout 90 python3 /tmp/os/drag.py $VMD "$@"; else timeout 90 python3 /tmp/os/dragabs.py $VMD "$@"; fi; }
for g in ${@:-SOL SPIDER FREECELL WINMINE MSHEARTS PINBALL}; do case $g in
SOL) $V run "$R$D\\SOL.EXE" >/dev/null; sleep $W; q $C ${SX:-100} ${SY:-140} wait 1.5; s SOL; q key alt-f4 wait 1;;
SPIDER) $V run "$R$D\\SPIDER.EXE" >/dev/null; sleep $W; q key ret wait 6; q key m wait 1; q key d wait 5; s SPIDER; q key alt-f4 wait 1 key n wait 1;;
FREECELL) $V run "$R$D\\FREECELL.EXE" >/dev/null; sleep $W; q key f3 wait 1 type 617 wait 1 key ret wait 4 $C 45 300 wait 1 $C 40 80 wait 2; s FREECELL; q key alt-f4 wait 1 key y wait 1;;
WINMINE) $V run "$R$D\\WINMINE.EXE" >/dev/null; sleep $W; q $C 150 230 wait 1 $C 200 270 wait 4; s WINMINE; q key alt-f4 wait 1;;
MSHEARTS) $V run "$R$D\\MSHEARTS.EXE" >/dev/null; sleep $W; q type rex wait 1 key ret wait 5; s MSHEARTS; q key alt-f4 wait 1;;
PINBALL) $V run "$R$D\\PINBALL\\PINBALL.EXE" >/dev/null; sleep $((W+6)); $V q hmp "sendkey spc 1500" >/dev/null; sleep 5; for i in 1 2 3 4 5 6; do $V q hmp "sendkey z 200" >/dev/null; sleep .4; $V q hmp "sendkey slash 200" >/dev/null; sleep .4; done; s PINBALL; q key alt-f4 wait 2;;
esac; done
