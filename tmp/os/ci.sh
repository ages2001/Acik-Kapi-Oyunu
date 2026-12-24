#!/bin/bash
# ci.sh "message" : commit sources on wk-os with the two lines
cd /home/claude/wt/os; git add src include tools packages build docs catalog runtime
git reset -q build/obj 2>/dev/null
git commit -q -m "$1

Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>
Claude-Session: https://claude.ai/code/session_01XPLMLg1dkVTfMDTLcPG2qr" && git log --oneline -1
