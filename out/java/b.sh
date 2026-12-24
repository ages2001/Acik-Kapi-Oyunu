#!/bin/bash
# b.sh [parts...] : build REX (default: shim), and both loaders whenever the number of the way of preparing changed
source /home/claude/out/java/env.sh; cd $REPO
[ $# -gt 0 ] || set -- shim
for p in "$@"; do build/build.sh $p 2>&1 | grep -i "error\|fail\|Warning! W[^2]" | head -20; done
n=$(grep -o '"[0-9A-F]*"' build/obj/rexprep.h | tr -d '"')
if ! grep -aq "$n" bin/x86/REXLDR.exe || ! grep -aq "$n" bin/x86/REXLDR.com; then
    echo "way $n: loaders"; for p in loader setup; do build/build.sh $p 2>&1 | grep -i "error\|fail" | head; done
fi
grep -aq "$n" bin/x86/REXLDR.exe && grep -aq "$n" bin/x86/REXLDR.com || echo "LOADERS DO NOT HAVE $n"
python3 -I tools/verify_build.py | tail -2; python3 -I tools/checkconv.py | tail -1
