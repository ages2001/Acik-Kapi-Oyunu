@echo off
set REX_TRACE=D:\T.TRC
del D:\T.TRC
D:
cd \NB\BIN
C:\REXAPPS\REX\REXLDR.EXE D:\NB\BIN\NETBEANS.EXE --jdkhome D:\J10 --userdir D:\NBU --cachedir D:\NBC
