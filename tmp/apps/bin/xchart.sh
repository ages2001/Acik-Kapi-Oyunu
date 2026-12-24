#!/bin/bash
# xchart.sh BAT : boot (deploy), start Excel by the batch, close the recovery pane, type a small table, insert a chart, deselect it
source /home/claude/out/office/env.sh; $V state | grep -q running && $V off | tail -1; MEM=384 $V boot deploy gdb | tail -1; timeout 330 /tmp/apps/bin/st.sh $1 x 300
$V q rclick 300 240 >/dev/null; sleep 3; $V q key ctrl-home >/dev/null; sleep 1
for s in "NT 3.1" "NT 4.0" "XP"; do $V q type "$s" key ret >/dev/null; done; $V q key ctrl-home right >/dev/null; for s in 12 30 58; do $V q type "$s" key ret >/dev/null; done
$V q key ctrl-home >/dev/null; $V q key shift-down shift-down shift-right >/dev/null; sleep 2; $V q key alt-f1 >/dev/null; sleep 4; $V settle 20 100 | tail -1; $V q key esc esc >/dev/null; sleep 6; $V shot ${2:-/tmp/apps/xc.png}
