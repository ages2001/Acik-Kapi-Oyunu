from PIL import Image,ImageDraw,ImageFont
im=Image.new('RGB',(700,330),'white'); d=ImageDraw.Draw(im); y=2
for f in ('/home/claude/wt/uwp/runtime/fonts/REXUISB.TTF','/home/claude/wt/uwp/runtime/fonts/REXUIB.TTF','/tmp/uwp/wpfx/drive_c/REXAPPS/REX/REXFONTS/SEGUISB.TTF','/tmp/uwp/wpfx/drive_c/REXAPPS/REX/REXFONTS/SEGOEUIB.TTF'):
    d.text((5,y),'56 Standard',font=ImageFont.truetype(f,46),fill='black'); d.text((400,y+20),f[-12:]+' Standard',font=ImageFont.truetype(f,20),fill='black'); y+=80
im.save('/tmp/uwp/z.png')
