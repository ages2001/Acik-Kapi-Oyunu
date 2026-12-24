#!/bin/bash
# qb.sh : quick build of the x86 set with regenerated stubs; prints problems
source /tmp/apps/env.sh; cd $REPO
[ "$1" = stubs ] && { python3 -I tools/mkstubs.py >/dev/null; python3 -I tools/mkbulk.py >/dev/null; python3 -I tools/mkstubs.py >/dev/null; }
QUICK=1 bash build/build.sh all > /tmp/apps/qb.log 2>&1; grep -i "error\|undefined\|fail" /tmp/apps/qb.log | head -12; grep -q "^\[done\]" /tmp/apps/qb.log || { tail -5 /tmp/apps/qb.log; echo QUICK BUILD FAILED; exit 1; }
python3 -I tools/verify_build.py | grep -v " ok\|^OK\|loadability\|imports of" | grep -v "x64\|all required\|problem(s)" | head -5; echo quick build done
