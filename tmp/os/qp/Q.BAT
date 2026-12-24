@echo off
C:
cd \
copy A:\QPRPTST.EXE C:\
C:\QPRPTST.EXE A:\N.TXT
call D:\T.BAT C:\QPRPTST.EXE A:\R.TXT
exit
