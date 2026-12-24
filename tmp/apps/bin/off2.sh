#!/bin/bash
# off2.sh : shut the guest down; "cannot respond to the End Task request" is answered with End Task; the disks are checked afterwards
source /home/claude/out/office/env.sh; ( $V off > /tmp/apps/off.log 2>&1 ) & p=$!
for i in $(seq 1 40); do sleep 6; kill -0 $p 2>/dev/null || break; $V q key alt-e >/dev/null 2>&1; done; wait $p; cat /tmp/apps/off.log; $V state; bash /tmp/apps/bin/fsck.sh 1
