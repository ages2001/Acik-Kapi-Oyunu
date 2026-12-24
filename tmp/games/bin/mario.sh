#!/bin/bash
# mario.sh: end the game in my VM, bring in the new REXDX.DLL, start again, wait for the title's statistics
source /tmp/games/bin/v.sh
$V q key alt-f4 wait 5 >/dev/null
cat > /tmp/games/t/GO.BAT <<'X'
copy A:\REXDX.DLL C:\REXAPPS\REX\REXDX.DLL
del D:\MARIO\TR.TXT
set REX_TRACE=D:\MARIO\TR.TXT
D:
cd D:\MARIO
C:\REXAPPS\REX\REXLDR.EXE D:\MARIO\WORLDC~1.EXE
X
sed -i 's/$/\r/' /tmp/games/t/GO.BAT
/tmp/games/bin/fl.sh $REPO/bin/x86/REXDX.dll /tmp/games/t/GO.BAT
$V get D:/MARIO/TR.TXT /tmp/games/m/tr_old.txt >/dev/null 2>&1
$V run 'A:\GO.BAT' >/dev/null
for i in $(seq 1 60); do
  python3 -c "import time; time.sleep(3)"
  $V get D:/MARIO/TR.TXT /tmp/games/m/tr_nt.txt >/dev/null 2>&1 || continue
  [ "$(head -c 40 /tmp/games/m/tr_nt.txt)" = "$(head -c 40 /tmp/games/m/tr_old.txt)" ] && continue
  [ "$(grep -c 'frames in' /tmp/games/m/tr_nt.txt)" -ge ${1:-5} ] && break
done
grep "REXDX" /tmp/games/m/tr_nt.txt | tail -${2:-4}
$V shot /tmp/games/m/mar.png
