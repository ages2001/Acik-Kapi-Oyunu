#!/bin/bash
# ci.sh MESSAGE-FILE : commit without bin/ (the project's binaries are the coordinator's), and keep the ones just built in place
source /tmp/apps/env.sh; cd $REPO || exit 1; S=/tmp/apps/x/binsave; rm -rf $S; cp -a bin $S
git checkout -q -- bin; git add src include tools packages build docs catalog runtime res; git commit -q -F "$1"; r=$?; cp -a $S/. bin/; rm -rf $S; git log --oneline | head -1; exit $r
