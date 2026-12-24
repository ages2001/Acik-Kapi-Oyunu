#!/bin/bash
# runapps.sh OUTDIR WAIT "CMD1" "CMD2" ... : runs each command through the
# Task List's New Task field of a running NT guest (q.sock in the cwd), waits,
# takes a screenshot OUTDIR/NN.png, then closes the foreground window (Alt+F4).
out=$1; w=$2; shift 2; mkdir -p "$out"; n=$(cat "$out/list.txt" 2>/dev/null | wc -l)
Q="python3 /home/claude/sr/qmp.py q.sock"
for c in "$@"; do
  n=$((n+1)); nn=$(printf %02d $n)
  $Q key ctrl-esc wait 3 key alt-n wait 1 type "$c" wait 1 key ret wait "$w" shot "$out/$nn.png" >/dev/null
  echo "$nn $c" >> "$out/list.txt"
done
