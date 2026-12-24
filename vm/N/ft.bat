@echo off
set L=C:\REXAPPS\REX\REXLDR
set REX_TRACE=D:\FSC.TRC
D:
cd \LANG
%L% D:\FS\FSC.EXE --nologo --out:D:\LANG\FF.EXE D:\LANG\F.FS > FSC.OUT
set REX_TRACE=
%L% D:\LANG\FF.EXE > FF.OUT
