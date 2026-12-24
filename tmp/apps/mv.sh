#!/bin/bash
# mv.sh UP LEFT : move the active window by the keyboard (steps)
source /tmp/apps/env.sh; $V q key alt-spc wait 1 key m wait 1 $(for i in $(seq 1 $1); do echo -n "key up "; done) $(for i in $(seq 1 $2); do echo -n "key left "; done) key ret wait 1 >/dev/null; $V settle 2 40 >/dev/null
