@echo off
C:\REXAPPS\REX\REXLDR.EXE A:\NSTEST.EXE
net start msiserver > D:\NS.TXT 2>&1
net start >> D:\NS.TXT
net stop msiserver >> D:\NS.TXT 2>&1
