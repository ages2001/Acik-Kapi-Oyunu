#!/bin/bash
# wi.sh [QUIET=25] [MAX=560] : wait until the trace has not grown for QUIET seconds; then a screenshot
source /tmp/apps/env.sh; Q=${1:-25}; M=${2:-560}; t0=$(date +%s); l=-1; t=$t0
while :; do
  $V get D:/APPS/TR.TXT /tmp/apps/x/tr.wi >/dev/null 2>&1; n=$(stat -c %s /tmp/apps/x/tr.wi 2>/dev/null || echo 0); now=$(date +%s)
  [ "$n" != "$l" ] && { l=$n; t=$now; }
  [ $((now-t)) -ge $Q ] && { echo "quiet after $((now-t0)) s, trace $n bytes"; break; }
  [ $((now-t0)) -ge $M ] && { echo "still busy after $M s, trace $n bytes"; break; }
  python3 -c "import time; time.sleep(5)"
done
cp /tmp/apps/x/tr.wi /tmp/apps/tr.txt; $V shot /tmp/apps/s.png >/dev/null; tr -d '\0' < /tmp/apps/tr.txt | tail -3 | cut -c1-150
