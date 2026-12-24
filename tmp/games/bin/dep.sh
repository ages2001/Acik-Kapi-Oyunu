#!/bin/bash
# VM off: this worktree's REX into the guest, REXDX.DLL included
source /tmp/games/bin/v.sh
$V deploy | tail -1
$V put $REPO/bin/x86/REXDX.dll C:/REXAPPS/REX/REXDX.DLL | tail -1
