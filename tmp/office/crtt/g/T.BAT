@echo off
set REX_TRACE=D:\CRTT\TR.TXT
d:
cd \CRTT
for %%i in (cpp data dir environ file heap locale misc printf scanf signal string time) do C:\REXAPPS\REX\REXLDR.COM D:\CRTT\%%i.exe > D:\CRTT\%%i.txt
echo done > D:\CRTT\DONE.TXT
