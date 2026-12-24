#!/bin/bash
# commit sources (never bin/) on this worker's branch; message from stdin
source /home/claude/out/games/env.sh; cd $REPO
git checkout -q -- bin 2>/dev/null
git add src include tools packages build/*.sh build/*.py docs catalog runtime 2>/dev/null
git status --short | grep "^[AMDR]" | head -40
(cat; echo; echo "Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>"; echo "Claude-Session: https://claude.ai/code/session_01XPLMLg1dkVTfMDTLcPG2qr") | git commit -q -F - && git log --oneline -1
