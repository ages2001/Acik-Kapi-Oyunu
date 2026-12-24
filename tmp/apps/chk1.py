import sys
a=open('A.BIN','rb').read(); b=open('B.BIN','rb').read(); w,h,st=152,32,20
g=lambda d,x,y:(d[(h-1-y)*st+x//8]>>(7-x%8))&1
bad=0; out=0
for y in range(h):
    for x in range(w):
        e=g(a,x-13+5,y-3+5) if 13<=x<93 and 3<=y<23 else g(a,x,y)
        if e!=g(b,x,y):
            bad+=1
            if bad<5: print('wrong at',x,y)
print('wrong pixels',bad)
