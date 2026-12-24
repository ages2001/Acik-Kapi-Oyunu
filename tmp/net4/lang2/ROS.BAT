@echo off
set L=C:\REXAPPS\REX\REXLDR.EXE
D:
cd \LANG
%L% D:\ROS\CSC.EXE /nologo /langversion:latest /out:D:\LANG\RR.EXE D:\LANG\R.CS > ROSC.OUT
echo csc %ERRORLEVEL% >> ROSC.OUT
%L% D:\LANG\RR.EXE > RR.OUT
%L% D:\ROS\VBC.EXE /nologo /langversion:latest /out:D:\LANG\RV.EXE D:\LANG\V.VB > ROSV.OUT
%L% D:\LANG\RV.EXE > RV.OUT
%L% D:\ROS\CSI.EXE D:\LANG\S.CSX > CSI.OUT
echo done > ROSD.TXT
