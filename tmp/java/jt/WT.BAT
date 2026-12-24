@echo off
D:
cd \JT
set REX_TRACE=D:\T.TRC
del D:\T.TRC
C:\REXAPPS\REX\REXLDR.COM %1\java.exe -cp D:\JT\JT.JAR %2 %3 > OUT.TXT 2>&1
