# smk2.sh OUT CMD1 CMD2 : two programs on M with the build in RetroExtender (deploy first), 60 s each
export VMN=M MEM=256; source /home/claude/out/me/env.sh; cd /home/claude/vm/M
for i in 1 2; do c="$2"; [ $i = 2 ] && c="$3"; $V rex "$c" 2>&1 | tail -n 1; $V q wait 55 shot /tmp/net4/s$i.png | tail -n 1; [ $i = 1 ] && $V q key alt-f4 wait 6 >/dev/null; done
python3 -c "
from PIL import Image
a=Image.open('/tmp/net4/s1.png');b=Image.open('/tmp/net4/s2.png');c=Image.new('RGB',(1290,480),'white');c.paste(a,(0,0));c.paste(b,(650,0));c.save('$1')"
