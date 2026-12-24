import re,math
from PIL import Image,ImageDraw,ImageFont
t=open('/home/claude/wt/uwp/src/winrt/wrtsym.c').read()
G=[(int(a,16),b) for a,b in re.findall(r'\{ 0x([0-9A-F]{4}), "([^"]*)" \}',t) if b[0]!='=']
em=48; N=16; W=N*76; H=(len(G)//N+1)*72
im=Image.new('L',(W,H),255); d=ImageDraw.Draw(im)
for i,(c,s) in enumerate(G):
    x=(i%N)*76+14; y=(i//N)*72+4; q=lambda ch:(ord(ch)-65)*em/24
    d.text((x,y+em+4),'%X'%c,fill=0)
    for p in s.split():
        if p[0] in 'o.': cx,cy,r=x+q(p[1]),y+q(p[2]),q(p[3]); d.ellipse((cx-r,cy-r,cx+r,cy+r),outline=0,width=3,fill=0 if p[0]=='.' else None)
        elif p[0]=='(':
            cx,cy,r=x+q(p[1]),y+q(p[2]),q(p[3]); a,b=[(ord(k)-65)*math.pi/12 for k in p[4:6]]
            if b<a: b+=2*math.pi
            d.line([(cx+r*math.cos(a+(b-a)*k/40),cy+r*math.sin(a+(b-a)*k/40)) for k in range(41)],fill=0,width=3)
        else:
            f=p[0]=='@'; p=p[1:] if f else p; pts=[(x+q(p[k]),y+q(p[k+1])) for k in range(0,len(p)-1,2)]
            if f: d.polygon(pts,fill=0)
            elif len(pts)>1: d.line(pts,fill=0,width=3,joint='curve')
im.save('/tmp/uwp/sym.png'); print(len(G),im.size)
