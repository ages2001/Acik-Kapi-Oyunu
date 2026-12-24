#!/bin/bash
# st.sh BAT PAT SECS : (guest running) start an Office batch and wait until its trace shows PAT (default: quiet for 40 s)
source /home/claude/out/office/env.sh; T=D:/T1/TR-$1.TXT; [ "$1" = WORDT ] && T=D:/T1/TR-WORD.TXT; [ "$1" = EXCELM -o "$1" = EXCELG ] && T=D:/T1/TR-EXCEL.TXT
$V fl /tmp/office/bat/$1.BAT; $V run "A:\\$1.BAT"; [ "$1" = PPTG ] && T=D:/T1/TR-PPT.TXT; t0=$(date +%s); q=0; l=""
while [ $(( $(date +%s) - t0 )) -lt ${3:-300} ]; do python3 -c "import time; time.sleep(8)"; $V get $T 2>/dev/null > /tmp/apps/st.tr; n=$(tail -1 /tmp/apps/st.tr | cut -c1-60); [ $(( $(date +%s) - t0 )) -gt 60 ] && [ "$n" = "$l" ] && q=$((q+1)) || q=0; l="$n"; [ $q -ge 5 ] && break; done; echo "$(( $(date +%s) - t0 )) s: $l"
