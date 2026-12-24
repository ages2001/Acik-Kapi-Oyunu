@echo off
set REX_TRACE=D:\VS\T2.TXT
D:
cd \VS
if exist T2.TXT del T2.TXT
start C:\REXAPPS\REX\REXLDR.EXE C:\PROGRA~1\MICROS~4\CODE.EXE
exit
