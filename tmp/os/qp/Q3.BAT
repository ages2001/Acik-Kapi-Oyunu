@echo off
C:
cd \
copy A:\QPRPTST.EXE C:\
copy A:\DRVLIST.EXE C:\
C:\QPRPTST.EXE A:\N.TXT
call D:\T.BAT C:\QPRPTST.EXE A:\R.TXT
call D:\T.BAT C:\DRVLIST.EXE A:\DL.TXT
exit
