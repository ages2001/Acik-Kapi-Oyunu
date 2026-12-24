#!/bin/bash
# wt.sh install | play NAME FILE SHOT_AFTER_SECONDS TOTAL [options...]
P=/tmp/media/wpfx/drive_c; R=${R:-/home/claude/wt/media/runtime/rosrt}; W=/tmp/media/bin/wine.sh; D=/tmp/media/w
pgrep -f "Xvfb :88" >/dev/null || (Xvfb :88 -screen 0 1024x768x24 >/dev/null 2>&1 &)
case "$1" in
install)
  for f in quartz devenum msdmo rexmedia qedit qcap amstream qasf wmvcore; do [ -e $R/$f.dll ] || continue; [ ! -e $P/windows/system32/$f.dll ] || unlink $P/windows/system32/$f.dll; cp $R/$f.dll $P/windows/system32/$f.dll; done
  [ ! -e $P/GRTEST.EXE ] || unlink $P/GRTEST.EXE; cp ${GR:-/tmp/media/w/GRTEST.exe} $P/GRTEST.EXE
  cd $P; for f in devenum quartz devenum rexmedia qedit qcap amstream qasf; do [ -e $R/$f.dll ] || continue; RT='C:\reg.txt' timeout 60 $W regsvr32 /s $f.dll >/dev/null 2>&1; echo "$f $?"; done;;
play)
  N=$2; F=$3; S=$4; T=$5; shift 5; cd $P; for f in tr.txt GRTEST.LOG; do [ ! -e $f ] || unlink $f; done
  (RT='C:\tr.txt' RWT=${RWT:-} timeout $T $W GRTEST.EXE "C:\\f\\$F" "$@" > $D/$N.out 2>&1 &)
  python3 -c "import time; time.sleep($S)"; import -display :88 -window root $D/$N.png
  for i in $(seq 1 $((T-S))); do grep -q " OK$\| NOT PLAYED$" GRTEST.LOG 2>/dev/null && break; python3 -c "import time; time.sleep(1)"; done
  grep -v "position" GRTEST.LOG | head -${L:-80}; echo ...; grep position GRTEST.LOG | awk 'NR%8==1' | head -12; tail -3 GRTEST.LOG; [ -s tr.txt ] && { echo "--- trace"; cut -c1-200 tr.txt | sort -k5 | uniq -c -f4 | sort -k2n | head -${TL:-25}; }; grep -v "^ *[0-9]* " $D/$N.out | head -5;;
esac
exit 0
