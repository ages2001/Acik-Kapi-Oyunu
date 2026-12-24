import re,sys
B=int(sys.argv[3],16) if len(sys.argv)>3 else 0x2700000
m={B+int(l.split()[1],16):l.split()[0] for l in open('/tmp/apps/ogl.exp')}
o=open(sys.argv[2],'w')
for l in open(sys.argv[1]): o.write(re.sub(r'0x([0-9a-f]{7,8})',lambda x:m.get(int(x.group(1),16),x.group(0)),l))
