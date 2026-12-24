from PIL import Image
C={'.':(255,255,255),'#':(0,0,0),'g':(128,128,128),'l':(192,192,192),'G':(0,255,0),'d':(0,128,0),'R':(255,0,0),'m':(128,0,0),'Y':(255,255,0),'B':(0,0,128)}
W,H=32,16
def new():
    a=[['.']*W for _ in range(H)]
    for x in range(W): a[0][x]=a[H-1][x]='g'
    for y in range(H): a[y][0]=a[y][W-1]='g'
    for i in range(4):                          # the arrow of the menu
        for x in range(i,7-i): a[6+i][21+x]='#'
    return a
def put(a,x,y,rows):
    for j,r in enumerate(rows):
        for i,c in enumerate(r):
            if c!=' ': a[y+j][x+i]=c
drive=["  ggggggggggg ",
       " g.........l#",
       "g.........l##",
       "gggggggggggg#",
       "glllllllllll#",
       "glllllllGdll#",
       "glgggggllll l#".replace(' ',''),
       "glllllllllll#",
       "#############"]
local=new(); put(local,3,4,[r[:13] for r in drive])
one=["  ##","##Y#","#YY#","##Y#"," #Y#"," #Y#"," #Y#"," ###"]
adv=new(); put(adv,3,5,[r[:13] for r in drive]); put(adv,12,2,one)
x=new(); put(x,5,3,["RR.....RR","RRR...RRR",".RRR.RRR.","..RRRRR..","...RRR...","..RRRRR..",".RRR.RRR.","RRR...RRR","RR.....RR"])
net=new(); put(net,3,2,[r[:13] for r in drive]); put(net,3,11,["      gg     ","     BBBB    ","BBBBBBBBBBBBB"])
sets=[("advertised",adv),("absent",x),("local",local),("source",net)]
im=Image.new('RGB',(W*8*4,H*8))
for k,(n,a) in enumerate(sets):
    t=Image.new('RGB',(W,H)); [t.putpixel((i,j),C[a[j][i]]) for j in range(H) for i in range(W)]
    im.paste(t.resize((W*8,H*8),0),(k*W*8,0))
    assert all(len(r)==W for r in a)
im.save('/tmp/games/wmsi/art/a.png')
for n,a in sets: print("    {   /* %s */"%n); print("\n".join('        "%s",'%''.join(r) for r in a)); print("    },")
