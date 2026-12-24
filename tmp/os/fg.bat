@echo off
set REX_TRACE=D:\TR.TXT
start /min D:\FG.EXE D:\FG.TXT
C:\REXAPPS\REX\REXLDR.EXE %1 %2 %3
exit
