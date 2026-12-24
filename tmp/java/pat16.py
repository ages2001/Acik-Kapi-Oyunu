#!/usr/bin/env python3
"""pat16.py : what src/dx/dxscreen.c makes of a colour on NT 3.1's 16-colour screen (init_palette16 in Python); prints the mix and its mean"""
import math, sys, collections
vga=[0,0x800000,0x008000,0x808000,0x000080,0x800080,0x008080,0x808080,0xC0C0C0,0xFF0000,0x00FF00,0xFFFF00,0x0000FF,0xFF00FF,0x00FFFF,0xFFFFFF]
n31=[0,0xA80057,0x00A857,0xA8A857,0x0000A8,0xA857A8,0x57A8A8,0x87888F,0xC0C7C8]
def curve(v): return 0 if v<=0 else curve(160)*v//160 if v<160 else int(round(4080.0*math.exp(1.6*math.log(v/255.0))))
rgb=lambda x:((x>>16)&255,(x>>8)&255,x&255)
pe=[rgb(n31[i]) if i<9 else rgb(vga[i]) for i in range(16)]
q=[tuple(curve(c) for c in p) for p in pe]
at=[0 if i==0 else 255 if i==15 else i*16+8 for i in range(16)]; lv=[curve(a) for a in at]
def pat(c, W=77):
    R,G,B=c>>8,(c>>4)&15,c&15
    r,g,b=lv[R],lv[G],lv[B]; er=eg=eb=0; cd=[]
    pen=[((at[R]-p[0])**2*3+(at[G]-p[1])**2*4+(at[B]-p[2])**2*2)*W for p in pe]
    for n in range(16):
        best=min(range(16), key=lambda i:((r+er-q[i][0])**2*3+(g+eg-q[i][1])**2*4+(b+eb-q[i][2])**2*2+pen[i]))
        cd.append(best); er+=r-q[best][0]; eg+=g-q[best][1]; eb+=b-q[best][2]
    return cd
if __name__=='__main__':
    for a in sys.argv[1:]:
        v=int(a,16); c=((v>>12)&0xF00)|((v>>8)&0xF0)|((v>>4)&15); cd=pat(c); m=[sum(q[i][k] for i in cd)/16 for k in range(3)]
        want=[lv[c>>8],lv[(c>>4)&15],lv[c&15]]
        print(a, dict(collections.Counter('%02X%02X%02X'%pe[i] for i in cd)), 'light', [round(x) for x in m], 'wanted', want)
