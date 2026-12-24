# drag.py VMDIR x1 y1 x2 y2 : left button held, steps of 2 counts (no pointer acceleration)
import socket,json,sys,time
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]+'/q.sock'); f=s.makefile('rw')
def cmd(e,**a):
    f.write(json.dumps({'execute':e,'arguments':a})+'\n'); f.flush()
    while 1:
        r=json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
f.readline(); cmd('qmp_capabilities')
def rel(x,y): cmd('input-send-event',events=[{'type':'rel','data':{'axis':'x','value':x}},{'type':'rel','data':{'axis':'y','value':y}}]); time.sleep(.016)
def btn(d): cmd('input-send-event',events=[{'type':'btn','data':{'down':d,'button':'left'}}])
v=list(map(int,sys.argv[2:])); 
for i in range(40): rel(-100,-100)
cx=cy=0; st=[(v[i],v[i+1]) for i in range(0,len(v),2)]
for k,(x,y) in enumerate(st):
    while (cx,cy)!=(x,y):
        dx=max(-2,min(2,x-cx)); dy=max(-2,min(2,y-cy)); rel(dx,dy); cx+=dx; cy+=dy
    time.sleep(.3)
    if k==0: btn(True); time.sleep(.2)
btn(False)
