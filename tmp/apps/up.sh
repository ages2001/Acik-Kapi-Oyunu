#!/bin/bash
# up.sh : every REX binary that differs from the guest's
source /tmp/apps/env.sh; L=""
for f in REXLDR.exe REXCORE.dll REXRUND.exe REXDX.dll REXSHIM.dll; do $V get C:/REXAPPS/REX/$(echo $f | tr a-z A-Z) /tmp/apps/x/c.bin >/dev/null; cmp -s /tmp/apps/x/c.bin $REPO/bin/x86/$f || L="$L $f"; done
[ -n "$L" ] && exec /tmp/apps/push.sh $L; echo "nothing to push"
