import struct,bisect,subprocess,sys
def load(fn):
    d=open(fn,'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]; ns=struct.unpack_from('<H',d,pe+6)[0]; os_=pe+24+struct.unpack_from('<H',d,pe+20)[0]
    S=[struct.unpack_from('<IIII',d,os_+40*i+8) for i in range(ns)]; base=struct.unpack_from('<I',d,pe+0x34)[0]
    def o(r):
        for vs,va,rs,rp in S:
            if va<=r<va+max(vs,rs): return r-va+rp
    e=struct.unpack_from('<11I',d,o(struct.unpack_from('<I',d,pe+0x78)[0])); T={}
    for i in range(e[6]):
        p=o(struct.unpack_from('<I',d,o(e[8])+4*i)[0]); T[d[p:d.index(b'\0',p)].decode()]=struct.unpack_from('<I',d,o(e[7])+4*struct.unpack_from('<H',d,o(e[9])+2*i)[0])[0]
    return d,base,T,o

fn,name,n=sys.argv[1:4]; d,base,T,o=load(fn); a=base+T[name]; R={base+v:k for k,v in T.items()}
import re
t=subprocess.run(['objdump','-d','-M','intel','--start-address=0x%x'%a,'--stop-address=0x%x'%(a+int(n,0)),fn],capture_output=True,text=True).stdout
for l in t.split('\n')[7:]:
    for m in re.findall(r'0x([0-9a-f]{8})',l):
        if int(m,16) in R: l+='   ; '+R[int(m,16)]
    print(re.sub(r'\t([0-9a-f]{2} )+ *\t','\t',l))
