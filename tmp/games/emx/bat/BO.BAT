@echo off
D:
cd \G\BOCHS\DLXLINUX
set REX_TRACE=D:\T.TRC
del D:\T.TRC
C:\REXAPPS\REX\REXLDR.EXE ..\BOCHS.EXE -q -f bochsrc.bxrc
