import sys
P=[(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
h=lambda s:tuple(int(s[i:i+2],16) for i in (0,2,4))
bad=0
for l in open(sys.argv[1]):
    a,c,n=[h(x) for x in l.split()]
    d=lambda p:sum((x-y)**2 for x,y in zip(p,a))
    e=min(P,key=d)
    if c!=e: bad+=1; print(a,'->',c,'| nearest',n,'| euclid',e, d(c)-d(e))
print(bad)
