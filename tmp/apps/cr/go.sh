#!/bin/bash
# go.sh MINUTES "url [switch]" : boot with this build, start Chrome, a picture per minute (/tmp/apps/cr/m<N>.png), leave the guest running
source /tmp/apps/cr/net.env; $V state | grep -q running && $V off | tail -1; $V boot deploy net gdb 2>&1 | tail -1; bash /tmp/apps/cr/nic.sh || exit 1; rm -f /tmp/apps/cr/m*.png; $V run "D:\\CR\\${BAT:-CRW.BAT} $2"
for i in $(seq 1 $1); do sleep 58; $V shot /tmp/apps/cr/m$i.png >/dev/null; echo "$i min: relay $(grep -c . /tmp/net/relay.log), page $(grep -c example /tmp/net/relay.log)"; done; cp /tmp/apps/cr/m$1.png /tmp/apps/c1.png
