#!/bin/bash
# sync.sh : (in a worker's worktree, sources committed) take master's newest state, rebuild
set -e
cd "${REPO:?}"; git checkout -q -- bin
[ -z "$(git status --porcelain | grep -v '^??')" ] || { echo "commit your source changes first:"; git status --short | head; exit 1; }
git merge -q --no-edit master || { echo "CONFLICT - resolve, then: git commit --no-edit, and run sync.sh again"; git status --short | grep '^\(UU\|AA\|DU\|UD\)'; exit 1; }
python3 -I tools/mkstubs.py >/dev/null; python3 -I tools/mkbulk.py; python3 -I tools/mkstubs.py
git diff --quiet -- src || git commit -q -am "Regenerate stubs"
nice -n -10 bash build/build.sh all | grep -i "error\|warn\|done"; python3 -I tools/verify_build.py | tail -1
