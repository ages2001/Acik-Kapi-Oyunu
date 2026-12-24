#!/bin/bash
# clean12.sh : (VM off) remove what a stopped Office setup left on C:
V2="python3 /tmp/office/bin/vm.py"; source /home/claude/out/office/env.sh
[ "$($V2 state)" = off ] || { echo "VM runs"; exit 1; }
for d in C:/MSOCACHE "C:/WINNT31/INSTAL~1" C:/TEMP C:/CONFIG.MSI; do $V2 rmdir "$d" 2>/dev/null; done
mmd -i /home/claude/vm/office/w31.raw@@32256 ::/TEMP; $V2 ls C:/ | grep -i "free\|TEMP"
