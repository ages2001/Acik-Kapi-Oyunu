# vc.sh SHOT SECONDS FOLDER ["set X=Y & ..."]: starts an installed program with the newest build and a trace on NT 3.1
source /home/claude/out/uwp/env.sh; $V off >/dev/null; : > /tmp/uwp/TR.TXT; $V put /tmp/uwp/TR.TXT D:/APPS >/dev/null
printf '@echo off\r\nset REX_TRACE=D:\\APPS\\TR.TXT\r\n%bC:\\REXAPPS\\REX\\REXLDR.EXE C:\\REXAPPS\\%s\\REXAPPX.XML\r\n' "$4" "$3" > /tmp/uwp/G.BAT; $V put /tmp/uwp/G.BAT D:/APPS >/dev/null
MEM=${MEM:-256} $V boot deploy | tail -1; timeout 100 $V run 'D:\APPS\G.BAT' >/dev/null; python3 -c "import time; time.sleep($2)"; $V shot /tmp/uwp/$1.png
