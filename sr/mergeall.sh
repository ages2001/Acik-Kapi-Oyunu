#!/bin/bash
# mergeall.sh name:commit ... - merges one after the other; settles probes.lst and NEEDS_REX itself, stops at any other conflict
for x in "$@"; do n=${x%%:*}; c=${x##*:}; k=$(git rev-list --count HEAD..$c); [ "$k" = 0 ] && continue
  if ! git merge --no-edit -m "Merge of wk-$n ($c)" $c > /tmp/merge_$n.log 2>&1; then
    U=$(git diff --name-only --diff-filter=U | sort -u); L=""
    for f in $U; do case $f in src/test/probes.lst) python3 /home/claude/sr/both.py $f;; tools/verify_build.py) python3 /home/claude/sr/needs.py;; *) L="$L $f";; esac; done
    [ -n "$L" ] && { echo "== $n: conflict in$L"; exit 1; }
    git add -A src tools include && git commit -q -m "Merge of wk-$n ($c)"
  fi; echo "== $n: $k merged"
done; git log --oneline -1
