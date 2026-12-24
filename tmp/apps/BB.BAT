@echo off
set REX=C:\REXAPPS\REX\REXLDR.COM
C:
cd \WORK
echo start > C:\PRB\B.TXT
echo --- REX C:\NODE\NODE.EXE C:\WORK\W2.JS >> C:\PRB\B.TXT
%REX% C:\NODE\NODE.EXE C:\WORK\W2.JS >> C:\PRB\B.TXT 2>&1
echo --- REX C:\NODE\NODE.EXE C:\WORK\W3.JS 4 >> C:\PRB\B.TXT
%REX% C:\NODE\NODE.EXE C:\WORK\W3.JS 4 >> C:\PRB\B.TXT 2>&1
echo --- REX C:\NODE\NODE.EXE C:\WORK\HW.JS >> C:\PRB\B.TXT
%REX% C:\NODE\NODE.EXE C:\WORK\HW.JS >> C:\PRB\B.TXT 2>&1
echo --- set ELECTRON_RUN_AS_NODE=1 >> C:\PRB\B.TXT
set ELECTRON_RUN_AS_NODE=1 >> C:\PRB\B.TXT 2>&1
echo --- REX C:\PROGRA~1\MICROS~4\CODE.EXE C:\WORK\HW.JS --ms-enable-electron-run-as-node >> C:\PRB\B.TXT
%REX% C:\PROGRA~1\MICROS~4\CODE.EXE C:\WORK\HW.JS --ms-enable-electron-run-as-node >> C:\PRB\B.TXT 2>&1
copy C:\PRB\B.TXT A:\B.TXT
echo end > A:\END.TXT
exit
