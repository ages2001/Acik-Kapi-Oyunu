"""simdith.py TRUE.png SCREEN.png OX OY: REXDX's 16-colour table (dxscreen.c) applied to a picture, compared with a screenshot"""
import sys, math, numpy as np
from PIL import Image
bay=[0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5]
vga=[0,0x800000,0x008000,0x808000,0x000080,0x800080,0x008080,0x808080,0xC0C0C0,0xFF0000,0x00FF00,0xFFFF00,0x0000FF,0xFF00FF,0x00FFFF,0xFFFFFF]
n31=[0,0xA80057,0x00A857,0xA8A857,0x0000A8,0xA857A8,0x57A8A8,0x87888F,0xC0C7C8]
def curve(v):
    if v<=0: return 0
    if v<160: return curve(160)*v//160
    return int(4080.0*math.exp(1.6*math.log(v/255.0)))
def table(pal, cellpal):
    rgb=lambda p:[p>>16,(p>>8)&255,p&255]
    pe=[rgb(p) for p in pal]; cell=[[c>>4 for c in rgb(p)] for p in cellpal]
    q=[[curve(c) for c in p] for p in pe]; lum=[a*77+b*150+c*29 for a,b,c in q]
    at=[0 if not i else 255 if i==15 else i*16+8 for i in range(16)]; lv=[curve(a) for a in at]
    out=np.zeros((4096,16),np.uint8)
    for c in range(4096):
        ix=(c>>8,(c>>4)&15,c&15)
        m=[i for i in range(16) if tuple(cell[i])==ix]
        if m: out[c]=m[0]; continue
        t=[lv[k] for k in ix]; e=[0,0,0]; cd=[]
        pen=[sum(w*(at[ix[k]]-pe[i][k])**2 for k,w in enumerate((3,4,2)))*77 for i in range(16)]
        for n in range(16):
            best=min(range(16), key=lambda i: sum(w*(t[k]+e[k]-q[i][k])**2 for k,w in enumerate((3,4,2)))+pen[i])
            cd.append(best); e=[e[k]+t[k]-q[best][k] for k in range(3)]
        cd.sort(key=lambda i: lum[i])
        out[c]=[cd[bay[i]] for i in range(16)]
    return out
if __name__=='__main__':
    a=np.array(Image.open(sys.argv[1]).convert('RGB')).astype(int); b=np.array(Image.open(sys.argv[2]).convert('RGB')).astype(int); ox,oy=int(sys.argv[3]),int(sys.argv[4])
    show=np.array([[p>>16,(p>>8)&255,p&255] for p in n31+vga[9:]])
    h=min(400,480-oy); A=a[:h]; B=b[oy:oy+h,ox:ox+640]
    for name,pal in (('n31',n31+vga[9:]),('vga',vga)):
        T=table(pal,vga); c=((A[:,:,0]>>4)<<8)|((A[:,:,1]>>4)<<4)|(A[:,:,2]>>4)
        for py in range(4):
            y,x=np.mgrid[0:h,0:640]; P=T[c,((y+py)&3)*4+(x&3)]; C=show[P]
            print(name,py,'equal',round((C==B).all(2).mean(),3), end='; ')
            if py==0: keep=C; K=P
        d=keep[190:265,200:260].reshape(-1,3).mean(0).round(); print('dirt',d)
        Image.fromarray(keep.astype(np.uint8)).save('/tmp/games/n/mc/sim_%s.png'%name)
