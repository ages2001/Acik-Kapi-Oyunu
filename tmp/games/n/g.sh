# source this: the games VM with the standard tool, sound recorded
source /home/claude/out/games/env.sh; if [ -n "$SNDREC" ]; then AD="wav,id=a,path=/tmp/games/snd.wav,out.frequency=44100"; else AD="none,id=a"; fi      # SNDREC=1: record the sound (delete the file afterwards)
export EXTRA="-audiodev $AD -device AC97,audiodev=a" MEM=${MEM:-256} TBSIZE=${TBSIZE:-128}
V="python3 /tmp/games/n/vm.py"
Q="python3 /home/claude/sr/qmp.py $VM/q.sock"; N=/tmp/games/n
# keys KEY:WAIT[:HOLDms] ... : keys, a picture after each ($N/k1.png ...), all in $N/m.png;  -:WAIT only waits, c=X,Y:WAIT clicks
keys() { local n=0 s k w h l; l=""; for s in "$@"; do IFS=: read k w h <<<"$s"; case $k in -) ;; c=*) IFS=, read x y <<<"${k#c=}"; $Q rclick $x $y >/dev/null;; *) $Q hmp "sendkey $k ${h:-300}" >/dev/null;; esac; python3 -c "import time; time.sleep($w)"; n=$((n+1)); $Q shot $N/k$n.png >/dev/null; l="$l $N/k$n.png"; done; python3 -c "
import sys
from PIL import Image
f=sys.argv[2:]; c=min(3,len(f)); o=Image.new('RGB',(480*c,360*((len(f)+c-1)//c)))
for i,p in enumerate(f): o.paste(Image.open(p).convert('RGB').resize((480,360),Image.BOX if 0 else Image.LANCZOS),(480*(i%c),360*(i//c)))
o.save(sys.argv[1])" $N/m.png $l; }
export EXTRA="$EXTRA -nic user,model=rtl8139,restrict=on"
# since 23.12. 15:00 the games VM has the user's WINVBE 1.3 (800x600x16).  AC97 + AUDIONT.SYS + WINVBE + >= 256 MB = STOP 0A at boot, so: no AC97 unless SNDREC=1
[ -n "$SNDREC" ] || export EXTRA="-audiodev none,id=a -nic user,model=rtl8139,restrict=on"
gboot() { MEM=${1:-384} $V boot net nologon | tail -1; python3 $N/logon8.py; }
