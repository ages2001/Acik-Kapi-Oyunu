#!/bin/bash
cd /home/claude/wt/os; export REX_WINE_SRC=/home/claude/dl/osw OUT=/tmp/os/rosnew
# (msvcrt first: the import library of the others comes from runtime/rosrt's own)
for m in windowscodecs gdiplus riched20 msi mspatcha oleacc xmllite mlang dbghelp imagehlp prntvpt msdmo quartz devenum qedit qcap amstream wmvcore avifil32 msvfw32 msacm32 mciqtz32 rexnls msvcrt; do
  echo "== $m $(date +%T)"; bash tools/mkwine.sh $m > /tmp/os/mkw_$m.log 2>&1 && tail -1 /tmp/os/mkw_$m.log || { echo "FAILED $m"; tail -5 /tmp/os/mkw_$m.log; }
done; echo "== end $(date +%T)"
