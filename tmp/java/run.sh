#!/bin/bash
# run.sh BATCH-FILE WAIT SETTLE MAX : batch on a floppy, run it, wait, print the text output and the trace's interesting lines
source /home/claude/out/java/env.sh
B=$1; W=${2:-30}; S=${3:-8}; M=${4:-300}
sed -i 's/\r*$/\r/' $B
$V fl $B; $V run "A:\\$(basename $B | tr a-z A-Z)"; python3 -c "import time; time.sleep($W)"; $V settle $S $M
