#!/bin/bash
# dl.sh SYS : drive list and storage properties on a system of the NT family, stick attached
source /home/claude/out/nt/env.sh; export SYS=$1; source /tmp/os/sticknt.sh
timeout 440 $V boot deploy 2>&1 | tail -2
$V fl /tmp/os/qp/QPRPTST.EXE /tmp/os/etch/DRVLIST.EXE /tmp/os/qp/Q3.BAT; sleep 3
timeout 60 $V run 'cmd /c A:\Q3.BAT'; sleep ${2:-60}; $V shot /tmp/os/$1.png
f=$(ls -t /home/claude/vm/nt/$1/flop*.img | head -1); for t in N R DL; do mcopy -n -i $f ::/$t.TXT /tmp/os/qp/$t.$1; done
