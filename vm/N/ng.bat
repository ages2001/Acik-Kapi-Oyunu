@echo off
set FW=C:\WINNT31\MICROS~1.NET\FRAMEW~1\V40~1.303
set L=C:\REXAPPS\REX\REXLDR
%L% %FW%\NGEN.EXE executeQueuedItems /nologo > D:\NG6.TXT 2>&1
echo done > D:\NG7.TXT
