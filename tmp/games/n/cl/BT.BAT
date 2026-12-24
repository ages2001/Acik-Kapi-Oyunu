@echo off
d:
cd \MC1165
copy A:\BOOT.JAR D:\JT
del D:\JT\BT.TRC
del D:\JT\BT.TXT
set REX_TRACE=D:\JT\BT.TRC
:again
C:\REXAPPS\REX\REXLDR.COM D:\J8\BIN\JAVA.EXE -Xmx320m -Xms256m -Djava.library.path=natives -cp D:\JT\BOOT.JAR;MCDEMO.JAR bt.BOOT >> D:\JT\BT.TXT 2>&1
echo ---- >> D:\JT\BT.TXT
if exist D:\JT\STOP goto end
goto again
:end
