#!/bin/bash
# mkagent.sh NAME : a git worktree (branch wk-NAME) and an NT 3.1 test VM for one worker
set -e
N=$1; R=/home/claude/RetroExtender; W=/home/claude/wt/$N; V=/home/claude/vm/$N; O=/home/claude/out/$N
mkdir -p /home/claude/wt $O
[ -d $W ] || git -C $R worktree add -q -b wk-$N $W master
[ -e $W/runtime/vcrt ] || cp -a $R/runtime/vcrt $W/runtime/vcrt
mkdir -p $W/build/obj; cp -a $R/build/obj/. $W/build/obj/; find $W/build/obj -type f -exec touch {} +
[ -d $V ] || { mkdir -p $V; cp --sparse=always /home/claude/vm/base/w31.raw /home/claude/vm/base/d351.raw $V/; }
cat > $O/env.sh <<E
export VM=$V REPO=$W OUTDIR=$O WATCOM=/opt/watcom PATH=/opt/watcom/binl64:\$PATH
V="python3 /home/claude/sr/vm.py"
E
echo "ready: $W $V $O"
