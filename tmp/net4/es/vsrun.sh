export VMN=V MEM=384; source /home/claude/out/me/env.sh; cd /home/claude/vm/V
$V off | tail -1; mdel -i d351.raw@@32256 ::/VS.TRC 2>/dev/null; for d in $(mdir -b -i w31.raw@@32256 ::/ | command grep -i "/SIT[0-9]*\.TMP"); do mdeltree -i w31.raw@@32256 "${d%/}"; done
$V deploy | tail -1; $V boot | tail -1; $V fl vs.bat; $V run 'A:\VS.BAT' | tail -1; python3 -c "
import time
time.sleep(110)"; $V q key alt-n wait 9 key alt-a wait 2 key alt-n wait 9 shot /tmp/net4/v7.png | tail -1
