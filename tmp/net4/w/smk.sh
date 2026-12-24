# smk.sh REPO OUT : HxD and Notepad++ on M with REPO's build
export VMN=M MEM=256; source /home/claude/out/me/env.sh; export REPO=$1; cd /home/claude/vm/M; $V off | tail -n 1; $V deploy | tail -n 1; $V boot | tail -n 1
$V rex 'C:\PROGRA~1\NOTEPA~1\NOTEPA~1.EXE D:\FR.BAT' 2>&1 | tail -n 1; $V q wait 60 shot /tmp/net4/m2.png key alt-f4 wait 6 | tail -n 1; $V rex 'C:\PROGRA~1\HXD\HxD.exe D:\TEST.ZIP' 2>&1 | tail -n 1; $V q wait 50 shot /tmp/net4/m3.png | tail -n 1; python3 -c "
from PIL import Image
a=Image.open('/tmp/net4/m2.png');b=Image.open('/tmp/net4/m3.png');c=Image.new('RGB',(1290,480),'white');c.paste(a,(0,0));c.paste(b,(650,0));c.save('$2')"
