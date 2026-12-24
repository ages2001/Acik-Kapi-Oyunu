@echo off
set REX_TRACE=D:\T.TRC
del D:\T.TRC
D:
cd \NB\BIN
C:\REXAPPS\REX\REXLDR.EXE D:\NB\BIN\NETBEANS.EXE --userdir D:\NBU --cachedir D:\NBC
