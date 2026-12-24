# redo.sh "BATLINE" WAIT : off, deploy, clean TEMP + IS engine, boot, run a line, wait, shot a1
. /tmp/games/n/j.sh; export DDISK=e351.raw; C=/home/claude/vm/java/w31.raw@@32256
$V off | tail -1; [ -n "$NODEPLOY" ] || $V deploy | tail -1
[ -n "$KEEP" ] || { mdeltree -i $C ::/PROGRA~1/COMMON~1/INSTAL~1 2>/dev/null; mdeltree -i $C ::/TEMP; mmd -i $C ::/TEMP; }
jb8 ${MB:-512}; $V run "$1"; sleep $2; $V shot /tmp/java/a1.png
