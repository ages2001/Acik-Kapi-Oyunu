#!/bin/bash
# two.sh "qmp words" SECS : send, wait, picture /tmp/apps/c1.png
source /tmp/apps/cr/net.env; eval "\$V q $1" >/dev/null 2>&1; sleep ${2:-4}; $V shot /tmp/apps/c1.png | tail -1
