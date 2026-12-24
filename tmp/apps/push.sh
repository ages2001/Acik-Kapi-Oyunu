#!/bin/bash
# push.sh [FILE...] : REXSHIM (or the files named) of the quick build into the running guest, compressed; checks that it arrived
source /tmp/apps/env.sh; L=${@:-REXSHIM.dll}
for t in 1 2; do
  $V up $L >/tmp/apps/x/up.log 2>&1 || tail -2 /tmp/apps/x/up.log; ok=1
  for f in $L; do $V get C:/REXAPPS/REX/$(echo $f | tr a-z A-Z) /tmp/apps/x/rs_c.dll >/dev/null; cmp -s /tmp/apps/x/rs_c.dll $REPO/bin/x86/$f || ok=0; done
  [ $ok = 1 ] && { echo "pushed $L"; exit 0; }; python3 -c "import time; time.sleep(5)"
done
$V shot /tmp/apps/s.png >/dev/null; echo "NOT pushed (see s.png)"; exit 1
