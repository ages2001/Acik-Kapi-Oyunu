@echo off
set L=C:\REXAPPS\REX\REXLDR
D:
cd \JT
%L%.COM %1\java.exe -version > %2V.TXT 2>&1
type %2V.TXT
%L%.COM %1\java.exe -cp D:\JT\JT.JAR JCON1 D:\JT\%2C.TXT
%L%.EXE %1\javaw.exe -cp D:\JT\JT.JAR JWIN2
