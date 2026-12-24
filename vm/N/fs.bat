@echo off
set L=C:\REXAPPS\REX\REXLDR
set REX_TRACE=D:\FSC.TRC
D:
cd \LANG
%L% D:\FS\FSC.EXE @D:\LANG\F.RSP > FSC.OUT 2>&1
echo done > FSD.TXT
