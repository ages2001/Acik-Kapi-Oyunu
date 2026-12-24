@echo off
set REX_TRACE=D:\CR\TRC.TXT
set TEMP=D:\CR\TEMP
set TMP=D:\CR\TEMP
D:
CD \CHROME
IF EXIST D:\CR\TRC.TXT DEL D:\CR\TRC.TXT
C:\REXAPPS\REX\REXLDR.EXE D:\CHROME\CHROME.EXE --user-data-dir=D:\CR\PROF --no-first-run --no-default-browser-check --proxy-server=10.0.2.100:3128 --log-net-log=D:\CR\NET.TXT --net-log-capture-mode=Everything %1 >D:\CR\CROUT.TXT 2>D:\CR\CRERR.TXT
