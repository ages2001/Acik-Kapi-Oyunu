#!/bin/bash
# i12.sh [SECS] : a whole run: o12.sh, Install Now, then watch until the screen or the log stops changing (every 60 s, at most SECS)
source /home/claude/out/office/env.sh; V2="python3 /tmp/office/bin/vm.py"
[ -n "$NOSTART" ] || { /tmp/office/bin/o12.sh || exit 1; $V2 q rclick 319 211 wait 2 >/dev/null; echo "Install Now $(date +%H:%M:%S)"; python3 -c "import time; time.sleep(25)"; $V2 shot /tmp/office/prog.png >/dev/null; $V2 q key alt-tab >/dev/null; echo "Program Manager in front"; }
t0=$(date +%s); last=0
while [ $(( $(date +%s) - t0 )) -lt ${1:-400} ]; do
  python3 -c "import time; time.sleep(20)"
  $V2 get D:/APPS/TR.TXT > /tmp/office/tr.txt 2>/dev/null
  n=$(wc -l < /tmp/office/tr.txt)
  if grep -q "Execution halted\|SETUP.EXE.*process end" /tmp/office/tr.txt; then echo "HALT"; break; fi
  [ "$n" = "$last" ] && { same=$((same+1)); [ $same -gt ${Q:-8} ] && { echo "quiet"; break; }; } || same=0
  last=$n
done
$V2 shot /tmp/office/t1.png; grep -n "Execution halted" /tmp/office/tr.txt | cut -c1-200; tail -${T:-12} /tmp/office/tr.txt | cut -c1-220
