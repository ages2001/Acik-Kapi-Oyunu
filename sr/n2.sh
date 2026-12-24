#!/bin/bash
# n2.sh BAT SETTLE MAX : like n1.sh, setup logs of C:\TEMP removed first, their ends shown after
source /home/claude/out/me/env.sh; cd $VM; $V q key ret >/dev/null; $V off >/dev/null
for f in $($V ls C:/TEMP | awk '$2=="TXT"{print $1"."$2}'); do $V rm C:/TEMP/$f; done
/home/claude/sr/n1.sh "$@"
for f in $($V ls C:/TEMP | awk '$2=="TXT"{print $1"."$2}'); do echo "== $f"; $V get C:/TEMP/$f | tr -d '\0\r' | tail -${LN:-8} | cut -c1-260; done
