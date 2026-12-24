@echo off
set REX_TRACE=D:\SVC.TRC
C:\REXAPPS\REX\REXLDR.EXE D:\SVCQ.EXE > D:\SVCQ2.TXT
C:\REXAPPS\REX\REXLDR.EXE C:\WINNT31\Microsoft.NET\Framework\v2.0.50727\ngen.exe queue status > D:\NGEN.TXT
echo %ERRORLEVEL% done >> D:\NGEN.TXT
