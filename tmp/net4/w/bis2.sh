# bis2.sh COMMIT : Notepad++ on M with that commit's build
cd /home/claude/RetroExtender; git archive $1 bin/x86 runtime tools packages | tar -x -C /tmp/net4/mst
export VMN=M MEM=256 ; source /home/claude/out/me/env.sh; export REPO=/tmp/net4/mst; cd /home/claude/vm/M
$V q key alt-f4 wait 8 >/dev/null; $V off | tail -n 1; $V deploy | tail -n 1; $V boot | tail -n 1; $V rex 'C:\PROGRA~1\NOTEPA~1\NOTEPA~1.EXE D:\FR.BAT' | tail -n 1; $V q wait 100 shot /tmp/net4/b_$1.png | tail -n 1
