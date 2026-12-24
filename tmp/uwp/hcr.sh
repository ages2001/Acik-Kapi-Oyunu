# hcr.sh SHOT SECONDS [trace vars]: starts the installed game with the newest build (T.BAT: trace)
source /home/claude/out/uwp/env.sh; $V off >/dev/null; : > /tmp/uwp/TR.TXT; $V put /tmp/uwp/TR.TXT D:/APPS >/dev/null
printf '@echo off\r\nset REX_TRACE=D:\\APPS\\TR.TXT\r\n%sC:\\REXAPPS\\REX\\REXLDR.EXE C:\\REXAPPS\\HILLCLIM\\REXAPPX.XML\r\n' "$3" > /tmp/uwp/G.BAT; $V put /tmp/uwp/G.BAT D:/APPS >/dev/null
MEM=${MEM:-384} $V boot deploy | tail -1; timeout 100 $V run 'D:\APPS\G.BAT'; python3 -c "import time; time.sleep($2)"; $V shot $1
