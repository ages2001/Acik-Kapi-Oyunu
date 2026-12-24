#!/bin/bash
# bv.sh : regenerate stubs, build all, verify; exit 1 on any problem
source /tmp/apps/env.sh; cd $REPO
python3 -I tools/mkstubs.py >/tmp/apps/bv.log 2>&1 && python3 -I tools/mkbulk.py >>/tmp/apps/bv.log 2>&1 && python3 -I tools/mkstubs.py >>/tmp/apps/bv.log 2>&1 || { tail -5 /tmp/apps/bv.log; exit 1; }
bash build/build.sh all >/tmp/apps/bv.log 2>&1
grep -i "error\|warn\|undefined\|fail" /tmp/apps/bv.log | grep -v W202 | head -${N:-20}
grep -q "^\[done\]" /tmp/apps/bv.log || { echo BUILD FAILED; exit 1; }
python3 -I tools/verify_build.py > /tmp/apps/vb.log; if ! tail -1 /tmp/apps/vb.log | grep -q "all required"; then grep -v "ok" /tmp/apps/vb.log | tail -8; exit 1; fi
python3 -I tools/checkconv.py | tail -1 | grep -q " 0 mismatch" || { python3 -I tools/checkconv.py | tail -5; exit 1; }
echo BUILD OK
