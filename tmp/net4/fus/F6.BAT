@echo off
C:
cd \WINNT31\MICROS~1.NET\FRAMEW~1\V40~1.303
set REX_TRACE=D:\FUS.TRC
C:\REXAPPS\REX\REXLDR.EXE FUS2.EXE accessibility.dll mscorlib.dll > D:\FUS.TXT
