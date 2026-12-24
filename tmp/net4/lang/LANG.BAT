@echo off
set FW=C:\WINNT31\MICROS~1.NET\FRAMEW~1\V40~1.303
set L=C:\REXAPPS\REX\REXLDR.EXE
D:
cd \LANG
%L% %FW%\CSC.EXE /nologo /out:D:\LANG\HCS.EXE D:\LANG\H.CS > CSC.OUT
%L% D:\LANG\HCS.EXE
%L% %FW%\VBC.EXE /nologo /out:D:\LANG\HVB.EXE D:\LANG\H.VB > VBC.OUT
%L% D:\LANG\HVB.EXE
%L% %FW%\JSC.EXE /nologo /out:D:\LANG\HJS.EXE D:\LANG\H.JS > JSC.OUT
%L% D:\LANG\HJS.EXE
%L% %FW%\CSC.EXE /nologo /target:winexe /out:D:\LANG\WCS.EXE D:\LANG\W.CS > CSW.OUT
%L% D:\LANG\WCS.EXE
echo done > DONE.TXT
