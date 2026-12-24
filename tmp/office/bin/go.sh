#!/bin/bash
# go.sh [components] -- PROGPART SECS 'cmd' : build, check, reboot with the new REX, run a command under ntg.py, wait, screenshot b1.png, trace tail
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"; cd $REPO
while [ "$1" != "--" ]; do bash build/build.sh $1 2>&1 | grep -i "error\|warn\|undefined\|\[done"; shift; done; shift
python3 -I tools/verify_build.py | grep -v "^OK\|^loadab\|^$\|imports of REXSHIM\|all required"
[ -n "$DLG" ] && $V2 q key ret wait 3
$V2 boot deploy; /tmp/office/bin/exc.sh "$1" "$2" "$3"
$V2 change 120; for i in $(seq 1 ${N:-3}); do $V2 change ${W:-60}; done; $V2 settle 8 ${S:-60}; python3 /tmp/office/bin/excsum.py $VM/ntg.out 12; $V2 shot /tmp/office/b1.png; $V2 get D:/APPS/TR.TXT | grep -v "REXLDR\|long name" | tail -${T:-20} | cut -c1-250
