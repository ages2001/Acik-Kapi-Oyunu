#!/bin/bash
# bld.sh COMPONENT... : build.sh takes one component a call; then verify_build
source /home/claude/out/office/env.sh; cd $REPO
for c in "$@"; do QUICK=${QUICK:-1} bash build/build.sh $c 2>&1 | grep -i "error\|warn\|undefined"; done
git checkout -q -- src/loader/rexknm.h
python3 -I tools/verify_build.py | tail -1; ls -la --time-style=+%H:%M:%S bin/x86 | awk '{print $7, $6}' | sort -k2 | tail -8 | tr '\n' ' '
