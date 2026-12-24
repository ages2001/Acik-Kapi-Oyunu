#!/bin/bash
# fl.sh FILE... : files on floppy A: of my running VM
source /tmp/games/bin/v.sh
F=$VM/flg$(( $(date +%s) % 2 )).img
rm -f $F; mformat -C -f 1440 -i $F :: && mcopy -i $F "$@" ::/ && $V q hmp "change floppy0 $F raw" | tail -1
