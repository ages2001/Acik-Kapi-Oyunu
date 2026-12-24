import sys
a=open(sys.argv[1],'rb').read(); b=open('/home/claude/vm/os98/stick.img','rb').read(); c=open('/tmp/os/stick-before.img','rb').read(); n=len(a)//512
print('image sectors',n,'different',sum(1 for i in range(n) if a[i*512:i*512+512]!=b[i*512:i*512+512]),'; behind it changed',sum(1 for i in range(n,len(c)//512) if b[i*512:i*512+512]!=c[i*512:i*512+512]))
