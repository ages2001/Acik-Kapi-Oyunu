@echo off
del D:\T.TRC
set REX_TRACE=D:\T.TRC

D:
cd \G\B70
C:\REXAPPS\REX\REXLDR.EXE 86BOX.EXE -P D:\G\B70
