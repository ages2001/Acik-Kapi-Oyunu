#!/bin/bash
# npr.sh NAME [ARGS] : (VM on) run the throw-away probe /tmp/nt/pr/NAME.EXE natively from D:\ and print D:\NAME.TXT
source /home/claude/out/nt/env.sh; n=$1; shift; $V fl /tmp/nt/pr/$n.EXE > /dev/null 2>&1; $V run "cmd /c copy A:\\$n.EXE D:\\ && D: && cd \\ && $n $* && echo done> D:\\$n.OK"
for i in $(seq 1 ${MAX:-40}); do python3 -c "import time; time.sleep(2)"; $V ls D:/ 2>/dev/null | grep -q "^$n *OK" && break; done; $V get D:/$n.TXT
