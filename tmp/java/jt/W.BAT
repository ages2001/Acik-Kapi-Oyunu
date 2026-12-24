@echo off
D:
cd \JT
C:\REXAPPS\REX\REXLDR.COM %1\java.exe -cp D:\JT\JT.JAR %2 %3 > OUT.TXT 2>&1
