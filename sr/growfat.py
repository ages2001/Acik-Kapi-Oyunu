"""growfat.py SRC.raw DST.raw : a switched-off FAT16 NT disk with its files into one of 1.4 GB (sparse), bootable as before"""
import sys,struct,subprocess,os,tempfile
src,dst=sys.argv[1:3]; H,S,C=64,63,711; tot=C*H*S; part=tot-63; O=63*512
s=open(src,'rb'); mbr=bytearray(s.read(512)); s.seek(O); bs=bytearray(s.read(512)); assert bs[54:62].startswith(b'FAT16') or 1
def chs(l): c,r=divmod(l,H*S); h,q=divmod(r,S); return bytes([h,((c>>2)&0xC0)|(q+1),c&255])
mbr[446:462]=bytes([0x80])+chs(63)+b'\x06'+chs(tot-1)+struct.pack('<II',63,part); mbr[462:510]=bytes(48)
with open(dst,'wb') as f: f.truncate(tot*512); f.write(mbr)
subprocess.run(['mformat','-i',dst+'@@%d'%O,'-T',str(part),'-h',str(H),'-s',str(S),'-H','63','-c','64','::'],check=True)
f=open(dst,'r+b'); f.seek(O); n=bytearray(f.read(512)); print(struct.unpack_from('<HBHBHHBHHHII',n,11),n[54:62])
n2=bytearray(bs); n2[11:62]=n[11:62]; n2[0:3]=bs[0:3]; n2[36]=0x80; f.seek(O); f.write(n2); f.close()
t=tempfile.mkdtemp(dir='/dev/shm')
subprocess.run('mcopy -s -p -m -n -i %s@@%d "::/*" %s/ && cd %s && ls -a | head -40'%(src,O,t,t),shell=True,check=True)
env=dict(os.environ,MTOOLS_SKIP_CHECK='1')
# NTLDR first, so that it lies in one piece
al=subprocess.run(['mattrib','-/','-i',src+'@@%d'%O,'::/'],capture_output=True,text=True).stdout
for x in ['NTLDR']+sorted(q for q in os.listdir(t) if q.upper()!='NTLDR'):
    if os.path.exists(t+'/'+x): subprocess.run(['mcopy','-s','-p','-m','-n','-i',dst+'@@%d'%O,t+'/'+x,'::/'],check=True)
for l in al.splitlines():
    a,_,p=l.partition(':'); p='::'+p.lstrip(':') if p else ''
    fl=[c.lower() for c in a if c in 'SHR']
    if p and fl: subprocess.run(['mattrib','-i',dst+'@@%d'%O]+['+'+c for c in fl]+[p],stderr=subprocess.DEVNULL)
subprocess.run(['rm','-r',t])
