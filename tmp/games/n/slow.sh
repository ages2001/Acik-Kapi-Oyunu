#!/bin/bash
# slow.sh TEXT : types slowly (a slow PC loses keys that come faster than it takes them)
. /tmp/games/n/j.sh; a=(); t="$1"; for ((i=0;i<${#t};i++)); do c="${t:$i:1}"; a+=(type "$c" wait 0.35); done; $V q "${a[@]}" | tail -1
