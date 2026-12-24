#!/bin/bash
# off.sh : shut the running NT guest down cleanly (security dialog -> Shutdown) and stop QEMU
Q="python3 /home/claude/sr/qmp.py /home/claude/vm/C/q.sock"
$Q key ctrl-alt-delete wait 5 key alt-s wait 3 key ret wait ${1:-15} shot /home/claude/vm/C/off.png quit
