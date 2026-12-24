#!/bin/bash
# go.sh DIR WAIT PROGRAM ARGS... : a game on NT 3.1 through REX with the trace on (T.TRC), a picture k1.png after WAIT seconds
source /tmp/games/n/g.sh; d=$1; w=$2; shift 2
printf '@echo off\r\ndel D:\\T.TRC\r\nset REX_TRACE=D:\\T.TRC\r\n%s\r\nD:\r\ncd %s\r\nC:\\REXAPPS\\REX\\REXLDR.EXE %s\r\n' "$SETX" "$d" "$*" > $N/S.BAT; $V fl $N/S.BAT; $V run 'A:\S.BAT'; sleep $w; $V shot $N/k1.png; $V get D:/T.TRC $N/t.trc; grep -v "long name" $N/t.trc | tail -${TL:-15} | cut -c1-200
