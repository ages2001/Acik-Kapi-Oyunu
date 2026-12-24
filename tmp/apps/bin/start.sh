#!/bin/bash
# start.sh BAT TRACE : run a batch file in the guest; the first command after a boot is sometimes lost, so look for its trace and try again
source /tmp/apps/cr/net.env; for t in 1 2 3; do $V run "$1" >/dev/null; sleep 14; n=$($V get "$2" 2>/dev/null | wc -l); [ "$n" -gt 0 ] && { echo "started (try $t)"; exit 0; }; done; echo "NOT started"; exit 1
