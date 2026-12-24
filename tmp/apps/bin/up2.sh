#!/bin/bash
# up2.sh [small files] : like "vm.py up"; REXSHIM.DLL (compressed more than a floppy) in two halves on two floppies, the others with "vm.py up"
source /home/claude/out/office/env.sh; export TZ=Europe/Istanbul; T=$(mktemp -d); B=$REPO/bin/x86; [ "$1" = "-s" ] && ONLY=1
cp -p $B/REXSHIM.dll $T/REXSHIM.DLL; mscompress $T/REXSHIM.DLL >/dev/null || exit 1; split -b 1300000 -d -a 1 $T/REXSHIM.DLL_ $T/RS.; N=$(date +%s)
printf 'copy /b A:\\RS.0 C:\\RS.0\r\necho %s > C:\\RSOK0.TXT\r\nexit\r\n' $N > $T/U0.BAT; printf 'copy /b C:\\RS.0+A:\\RS.1 C:\\RS.DL_\r\nexpand C:\\RS.DL_ C:\\REXAPPS\\REX\\REXSHIM.DLL\r\ndel C:\\RS.0\r\ndel C:\\RS.DL_\r\necho %s > C:\\RSOK1.TXT\r\nexit\r\n' $N > $T/U1.BAT
for k in 0 1; do $V fl $T/RS.$k $T/U$k.BAT >/dev/null; $V ${UPH:-run} "A:\\U$k.BAT" >/dev/null; for i in $(seq 1 40); do sleep 3; $V get C:/RSOK$k.TXT 2>/dev/null | grep -q $N && break; [ $i = 40 ] && { echo "half $k did not arrive"; exit 1; }; done; done
rm -rf $T; sleep 2; echo "REXSHIM.DLL updated"; [ -n "$ONLY" ] || { $V up REXCORE.dll REXLDR.exe REXRUND.exe | tail -1; $V up REXLDR.com REXNONE.exe | tail -1; }
