import subprocess,struct,sys,numpy as np
from PIL import Image
im=Image.open('/tmp/games/n/wg.png').convert('RGB')
def row(y,x0,n,fmt):
    b=b''
    for x in range(x0,x0+n):
        r,g,bl=im.getpixel((x,y))
        b+=struct.pack('<H',(r>>3)<<11|(g>>2)<<5|bl>>3) if fmt==565 else struct.pack('<H',(r>>3)<<10|(g>>3)<<5|bl>>3) if fmt==555 else bytes((bl,g,r)) if fmt==24 else bytes((bl,g,r,0))
    return b
subprocess.run(['python3','/home/claude/sr/qmp.py','/home/claude/vm/games/q.sock','hmp','stop'],capture_output=True)
subprocess.run(['python3','/home/claude/sr/qmp.py','/home/claude/vm/games/q.sock','hmp','pmemsave 0 268435456 "/tmp/games/ram.bin"'],capture_output=True)
subprocess.run(['python3','/home/claude/sr/qmp.py','/home/claude/vm/games/q.sock','hmp','cont'],capture_output=True)
d=open('/tmp/games/ram.bin','rb').read()
for f in (565,555,24,32):
    c=0; w=[]
    for y in range(556,630,3):
        r=row(y,900,12,f); k=d.find(r)
        if len(set(r))>3 and k>=0: c+=1; w.append(hex(k))
    print(f,c,w[:5])
