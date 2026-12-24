from PIL import Image,ImageDraw,ImageFont
from fontTools.ttLib import TTFont
f=TTFont('/home/claude/wt/uwp/runtime/fonts/REXSYM.TTF'); c=sorted(f.getBestCmap())
F=ImageFont.truetype('/home/claude/wt/uwp/runtime/fonts/REXSYM.TTF',30); L=ImageFont.truetype('/home/claude/wt/uwp/runtime/fonts/REXUI.TTF',11)
n=34; W=n*44; H=(len(c)//n+1)*50; im=Image.new('RGB',(W,H),'white'); d=ImageDraw.Draw(im)
for i,x in enumerate(c):
    X=(i%n)*44+6;Y=(i//n)*50+3; d.rectangle((X,Y,X+29,Y+29),outline=(200,225,255)); d.text((X,Y),chr(x),font=F,fill='black'); d.text((X+2,Y+31),'%04X'%x,font=L,fill=(200,0,0))
im.save('/tmp/uwp/sym2.png'); print(im.size)
