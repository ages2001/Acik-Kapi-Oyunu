# dsm.py FILE RVA_START RVA_END : disassemble a small range of a very big PE without loading it all
import sys,struct,subprocess,tempfile
f=open(sys.argv[1],'rb'); h=f.read(4096); pe=struct.unpack_from('<I',h,0x3c)[0]; n=struct.unpack_from('<H',h,pe+6)[0]; o=pe+24+struct.unpack_from('<H',h,pe+20)[0]; B=struct.unpack_from('<I',h,pe+52)[0]
a,b=int(sys.argv[2],16),int(sys.argv[3],16)
for i in range(n):
    vs,va,rs,rp=struct.unpack_from('<IIII',h,o+40*i+8)
    if va<=a<va+vs:
        f.seek(rp+a-va); d=f.read(b-a); t=tempfile.NamedTemporaryFile(delete=False); t.write(d); t.close()
        print(subprocess.run(['objdump','-D','-b','binary','-mi386','-Mintel','--adjust-vma=0x%x'%a,t.name],capture_output=True,text=True).stdout.split('<.data>:')[1])
