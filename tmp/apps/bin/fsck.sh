#!/bin/bash
# fsck.sh : both disks of the office guest, read-only (VM off)
for f in c4.raw d351.raw; do D=$(losetup -r -o 32256 -f --show /home/claude/vm/office/$f) || exit 1; echo "== $f"; fsck.fat -n $D 2>&1 | tail -${1:-4}; losetup -d $D; done
