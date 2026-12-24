# hold.py SOCK X Y SECONDS SHOT [N]: goes to X,Y (relative mouse), holds the left button, N pictures on the way
import socket, json, sys, time, os
from PIL import Image
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f=s.makefile('rw'); f.readline()
def cmd(ex,**a):
    f.write(json.dumps({"execute":ex,"arguments":a})+"\n"); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd("qmp_capabilities")
def rel(dx,dy): cmd("input-send-event",events=[{"type":"rel","data":{"axis":"x","value":dx}},{"type":"rel","data":{"axis":"y","value":dy}}]); time.sleep(0.02)
def btn(d): cmd("input-send-event",events=[{"type":"btn","data":{"down":d,"button":"left"}}])
x,y,t,shot=int(sys.argv[2]),int(sys.argv[3]),float(sys.argv[4]),sys.argv[5]; n=int(sys.argv[6]) if len(sys.argv)>6 else 1
for i in range(40): rel(-100,-100)
cx=cy=0
while cx<x or cy<y: dx=min(4,x-cx); dy=min(4,y-cy); rel(dx,dy); cx+=dx; cy+=dy
btn(True)
for i in range(n):
    time.sleep(t/n); p=shot.replace('.png','%d.png'%i) if n>1 else shot; cmd("screendump",filename=p+'.ppm'); Image.open(p+'.ppm').save(p); os.unlink(p+'.ppm')
btn(False)
