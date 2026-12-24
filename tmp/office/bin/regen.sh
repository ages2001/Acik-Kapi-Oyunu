#!/bin/bash
source /home/claude/out/office/env.sh; cd $REPO
python3 -I tools/mkstubs.py >/dev/null && python3 -I tools/mkbulk.py | tail -1 && python3 -I tools/mkstubs.py | tail -1
