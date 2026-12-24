# is there text in the key field?  dark pixels right of the caret column, counted; the picture is not kept.  fieldink.py X1 Y1 X2 Y2
import subprocess, os, sys
from PIL import Image
t='/dev/shm/office_shot.png'; subprocess.run(['python3','/home/claude/sr/qmp.py','/home/claude/vm/office/q.sock','shot',t],capture_output=True)
im=Image.open(t).convert('L'); im.load(); os.unlink(t); b=[int(v) for v in sys.argv[1:5]] if len(sys.argv)>4 else [92,224,376,240]
print('dark pixels in the field:', sum(1 for v in im.crop(b).tobytes() if v<128))
