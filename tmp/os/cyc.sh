#!/bin/bash
# cyc.sh FILE... : shut 95 down, copy the files to C:\, (DEPLOY=1: renew REX), boot
source /home/claude/out/os/env.sh; $V off; for f in "$@"; do $V put "$f" C:/$(basename "$f" | tr a-z A-Z); done; $V boot ${DEPLOY:+deploy}
