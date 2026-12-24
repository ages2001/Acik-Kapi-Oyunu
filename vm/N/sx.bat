@echo off
set L=C:\REXAPPS\REX\REXLDR
%L% A:\SX.EXE
D:
cd \LANG
del FF.EXE
%L% D:\FS\FSC.EXE @D:\LANG\F.RSP > FSC.OUT 2>&1
if not exist FF.EXE goto end
%L% D:\LANG\FF.EXE > FF.OUT 2>&1
:end
echo done > FSD.TXT
