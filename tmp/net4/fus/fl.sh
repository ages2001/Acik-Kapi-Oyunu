cd /home/claude/vm/N || exit 1
source /home/claude/out/me/env.sh
$V fl /tmp/net4/fus/F2.BAT "$@" >/dev/null; $V run 'A:\F2.BAT' >/dev/null; python3 -c "import time; time.sleep(${W:-40})"; $V shot n8.png >/dev/null; $V get 'D:/FUS.TXT'; $V get 'D:/FUS.TRC' > /tmp/net4/fus/trc.txt; wc -l /tmp/net4/fus/trc.txt
