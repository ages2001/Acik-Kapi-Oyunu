@echo off
D:
cd \FUS
set REX_TRACE=D:\FUS.TRC
C:\REXAPPS\REX\REXLDR.EXE D:\FUS\FUS2.EXE accessibility.dll mscorlib.dll > D:\FUS.TXT
