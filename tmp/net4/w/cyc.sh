# build, deploy to V, start Visual C#, make a project; pictures v14 (start), v16 (project)
cd /home/claude/RetroExtender; export WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH; QUICK=1 timeout 550 bash build/build.sh all > /tmp/me.log 2>&1; command grep -i "error\|prepno" /tmp/me.log | head -n 5
export VMN=V MEM=384; source /home/claude/out/me/env.sh; cd /home/claude/vm/V; (timeout 250 $V off; mdel -i d351.raw@@32256 ::/VC.TRC; timeout 200 $V deploy; timeout 400 $V boot $1) 2>&1 | tail -n 1; $V fl VC.BAT; $V run 'A:\VC.BAT' | tail -n 1
