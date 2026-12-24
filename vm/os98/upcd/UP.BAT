@echo off
attrib -r C:\REXAPPS\REX\*.*
copy D:\REX*.* C:\REXAPPS\REX
copy D:\*.BAT C:\
copy D:\DBGRUN.EXE C:\
attrib -r C:\REXAPPS\REX\*.*
echo ok > C:\UPOK.TXT
exit
