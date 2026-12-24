@echo off
set PATH=C:\PY38;C:\GIT\CMD;C:\NODE;%PATH%
set HTTPS_PROXY=http://10.0.2.100:3128
set HTTP_PROXY=http://10.0.2.100:3128
C:
cd \
start C:\REXAPPS\REX\REXLDR.EXE C:\PROGRA~1\MICROS~4\CODE.EXE --proxy-server=http://10.0.2.100:3128 --extensions-dir=D:\EXT %1 %2 %3
exit
