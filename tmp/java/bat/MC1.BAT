d:
cd \MC189
set JAVA=C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE
set OPT=-Xmx256m -Dorg.lwjgl.util.Debug=true
set REX_TRACE=D:\JT\TR.TXT
del D:\JT\TR.TXT
MCDEMO.BAT --width 640 --height 400 > D:\JT\MC.TXT 2>&1
