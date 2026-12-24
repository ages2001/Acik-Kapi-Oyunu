#!/bin/bash
# take.sh NAME : (coordinator) merge branch wk-NAME into master, regenerate, rebuild, check
set -e
cd /home/claude/RetroExtender; git checkout -q -- bin
[ -z "$(git status --porcelain | grep -v '^??')" ] || { echo "master has uncommitted sources"; git status --short | head; exit 1; }
git merge -q --no-edit "wk-$1" || { echo CONFLICT; git status --short | grep '^\(UU\|AA\|DU\|UD\)'; exit 1; }
python3 -I tools/mkstubs.py >/dev/null; python3 -I tools/mkbulk.py; python3 -I tools/mkstubs.py
bash build/build.sh all | grep -i "error\|warn\|done"; python3 -I tools/verify_build.py | tail -1; python3 -I tools/checkconv.py | tail -1
git add -A src bin; git diff --cached --quiet || git commit -q -m "Merge wk-$1: regenerated stubs and binaries"
git log --oneline -1
