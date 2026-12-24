d:
cd \MC1165
set JAVA=C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE
set OPT=-Xmx320m -Xms256m -verbose:gc -Xloggc:D:\JT\MC4GC.TXT
MCDEMO.BAT --width 640 --height 400 > D:\JT\MC4.TXT 2>&1
