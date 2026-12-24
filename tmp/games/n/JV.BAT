@echo off
set REX_TRACE=D:\T.TRC
del D:\T.TRC
del D:\J.OUT
C:\REXAPPS\REX\REXLDR.COM D:\J10\BIN\JAVA.EXE -version > D:\J.OUT 2>&1
echo end >> D:\J.OUT
