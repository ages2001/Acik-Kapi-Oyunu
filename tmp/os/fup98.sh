#!/bin/bash
# fup98.sh : renew REXSHIM, REXLDR, REXCORE, REXUNI in the running 98 guest through two floppies; copies beside the programs go away
source ${1:-/home/claude/out/os/env98.sh}; D=/tmp/os/fup; mkdir -p $D; B=${B:-/home/claude/wt/os/bin/x86}
cp $B/REXSHIM.dll $D/REXSHIM.DLL; cp $B/REXLDR.exe $D/REXLDR.EXE; cp $B/REXCORE.dll $D/REXCORE.DLL; cp $B/REXUNI.dll $D/REXUNI.DLL; touch $D/*
cp /tmp/os/T98.BAT $D/
printf '@echo off\r\nattrib -r C:\\REXAPPS\\REX\\*.*\r\nC:\\WINDOWS\\COMMAND\\EXTRACT.EXE /Y /E /L C:\\REXAPPS\\REX A:\\S.CAB\r\nC:\r\nfor %%%%d in (WXP W2K PROGRA~1\\7-ZIP PROGRA~1\\NOTEPA~1) do attrib -r C:\\%%%%d\\REX*.DLL\r\nfor %%%%d in (WXP W2K PROGRA~1\\7-ZIP PROGRA~1\\NOTEPA~1) do del C:\\%%%%d\\REX*.DLL\r\ncd \\REXAPPS\\REX\r\nfor %%%%f in (REXSHIM.DLL REXLDR.EXE REXCORE.DLL REXUNI.DLL) do copy /b %%%%f+,,\r\necho ok > C:\\UPOK%%1.TXT\r\nexit\r\n' > $D/U.BAT
for s in "1 REXSHIM.DLL" "2 REXLDR.EXE REXCORE.DLL REXUNI.DLL"; do set -- $s; n=$1; shift
  rm -f $D/S.CAB; (cd $D && gcab -c -z -n S.CAB "$@" >/dev/null) || exit 1
  $V fl $D/S.CAB $D/U.BAT $D/T98.BAT; sleep 1; $V run "command /c A:\\U.BAT $n" >/dev/null; sleep ${WU:-15}; done
$V shot /tmp/os/fup.png >/dev/null; $V ls 'C:\REXAPPS\REX' | grep -i "REXSHIM\|REXLDR\|REXCORE\|REXUNI "
