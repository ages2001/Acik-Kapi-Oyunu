#!/bin/bash
# ci2.sh PATH... : commit only these paths on this worker's branch (never bin/); message from stdin
source /home/claude/out/games/env.sh; cd $REPO
for p in "$@"; do case "$p" in bin|bin/*|build/obj*) echo "not $p"; exit 1;; esac; done
git add "$@" || exit 1
(cat; echo; echo "Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>"; echo "Claude-Session: https://claude.ai/code/session_01XPLMLg1dkVTfMDTLcPG2qr") | git commit -q -F - && git log --oneline -1 && git show --stat HEAD | tail -8
