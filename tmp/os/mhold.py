"""mhold.py X Y HOLD PREFIX: walk the pointer to X,Y (relative mouse), press, picture, release, pictures"""
import socket,json,sys,time,os
s=socket.socket(socket.AF_UNIX); s.connect(os.environ['VM']+'/q.sock'); f=s.makefile('rw'); f.readline()
def cmd(e,**a):
    f.write(json.dumps({'execute':e,'arguments':a} if a else {'execute':e})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities')
def rel(dx,dy): cmd('input-send-event',events=[{'type':'rel','data':{'axis':'x','value':dx}},{'type':'rel','data':{'axis':'y','value':dy}}]); time.sleep(0.03)
def btn(d): cmd('input-send-event',events=[{'type':'btn','data':{'down':d,'button':'left'}}])
def pic(n): cmd('screendump',filename=n); time.sleep(0.3)
x,y,h,p=int(sys.argv[1]),int(sys.argv[2]),float(sys.argv[3]),sys.argv[4]
for i in range(40): rel(-100,-100)
cx=cy=0
while cx<x or cy<y: dx=min(2,x-cx); dy=min(2,y-cy); rel(dx,dy); cx+=dx; cy+=dy
time.sleep(1.5); pic(p+'0.ppm'); btn(True); time.sleep(h); pic(p+'1.ppm'); btn(False); time.sleep(0.5); pic(p+'2.ppm'); time.sleep(3); pic(p+'3.ppm')
