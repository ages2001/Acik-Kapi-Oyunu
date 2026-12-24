"""exp95.py DLL NAME... : the addresses of a DLL of Windows 95's at its base"""
import struct,glob,sys
f=[x for x in glob.glob('/tmp/os/sys95/*') if x.lower().endswith(sys.argv[1].lower())][0]; b=open(f,'rb').read(); pe=struct.unpack_from('<I',b,60)[0]; ib=struct.unpack_from('<I',b,pe+52)[0]
ns=struct.unpack_from('<H',b,pe+6)[0]; so=pe+24+struct.unpack_from('<H',b,pe+20)[0]; S=[struct.unpack_from('<8sIIII',b,so+40*i) for i in range(ns)]
o=lambda r:next(r-s[2]+s[4] for s in S if s[2]<=r<s[2]+max(s[1],s[3])); e=o(struct.unpack_from('<I',b,pe+120)[0]); n=struct.unpack_from('<I',b,e+24)[0]; fa,na,oa=struct.unpack_from('<III',b,e+28)
for i in range(n):
    q=o(struct.unpack_from('<I',b,o(na)+4*i)[0]); s=b[q:b.index(b'\0',q)].decode()
    if s in sys.argv[2:]: print('%s=%x'%(s,ib+struct.unpack_from('<I',b,o(fa)+4*struct.unpack_from('<H',b,o(oa)+2*i)[0])[0]))
