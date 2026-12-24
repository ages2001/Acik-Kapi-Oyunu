# rv.py RVA... : REXSHIM.DLL's functions at these offsets, from the current build's map
import re,struct,sys,os
R=os.environ['REPO']; d=open(R+'/bin/x86/REXSHIM.dll','rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; ib=struct.unpack_from('<I',d,pe+52)[0]
s=[]
for l in open(R+'/build/obj/REXSHIM.map',errors='replace'):
    m=re.match(r'^([0-9a-f]{8})[*+ ]*\s+(\S+)',l)
    if m and int(m.group(1),16)>=ib: s.append((int(m.group(1),16)-ib,m.group(2)))
s.sort()
for a in sys.argv[1:]:
    a=int(a,16); r=[x for x in s if x[0]<=a][-1]; n=[x for x in s if x[0]>a][0]; print(hex(a),r[1],'+%x'%(a-r[0]),' next',n[1])
