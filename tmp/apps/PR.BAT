@echo off
md C:\PRB
copy A:\ENVEMPTY.EXE C:\PRB
C:
cd \PRB
del OUT.TXT
set REX_TRACE=C:\PRB\TR.TXT
C:\REXAPPS\REX\REXLDR.COM C:\PRB\ENVEMPTY.EXE  > C:\PRB\OUT.TXT
copy C:\PRB\OUT.TXT A:\OUT.TXT
copy C:\PRB\TR.TXT A:\TR.TXT
echo end > A:\END.TXT
exit
