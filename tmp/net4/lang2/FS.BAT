@echo off
set L=C:\REXAPPS\REX\REXLDR.EXE
D:
cd \LANG
%L% D:\FS\FSC.EXE --nologo --out:D:\LANG\FF.EXE D:\LANG\F.FS > FSC.OUT
%L% D:\LANG\FF.EXE > FF.OUT
echo done > FSD.TXT
