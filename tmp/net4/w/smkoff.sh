export VMN=M MEM=256; source /home/claude/out/me/env.sh; cd /home/claude/vm/M; for i in 1 2 3 4 5 6; do $V q key ret wait 2 >/dev/null; done; $V q wait 8 key alt-f4 wait 5 >/dev/null
