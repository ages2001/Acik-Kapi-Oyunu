@echo off
A:\AED.EXE "A:\DBGRUN.EXE D:\DW2.TXT C:\WINNT31\SYSTEM32\DRWTSN32.EXE -p %%ld -e %%ld -g"
d:
A:\AED.EXE -crash D:\\MSVCRT.DLL
A:\AED.EXE "drwtsn32 -p %%ld -e %%ld -g"
