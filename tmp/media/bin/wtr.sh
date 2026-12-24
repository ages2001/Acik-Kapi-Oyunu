#!/bin/bash
# wtr.sh EXE OUTDIR TIMEOUT test... : tests one by one under Wine with my DLLs; a line of result for each
P=/tmp/media/wpfx/drive_c; E=$1; O=$2; T=$3; shift 3; mkdir -p $O; cp $E $P/T.EXE; cd $P
for t in "$@"; do timeout $T /tmp/media/bin/wine.sh T.EXE $t > $O/$t.txt 2>&1; r=$?
  printf '%-16s exit %3d  %s\n' $t $r "$(grep -a "tests executed" $O/$t.txt | tail -1 | sed 's/^[0-9a-f]*:[^ ]* //')"; done
