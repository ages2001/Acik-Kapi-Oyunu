#!/bin/bash
# ci.sh "subject" < body : commit what is staged, with the two lines the briefing asks for
cd /home/claude/wt/office
{ echo "$1"; echo; cat; echo; echo "Co-Authored-By: Claude Fable 5.2 <noreply@anthropic.com>"; echo "Claude-Session: https://claude.ai/code/session_01XPLMLg1dkVTfMDTLcPG2qr"; } | git commit -q -F - && git log --oneline -1
