# a 2 GB C: disk for the office worker's NT 3.1 (the original w31.raw is 400 MB): same files, same boot code, new FAT16 volume
import struct, subprocess, os, shutil, tempfile
VM='/home/claude/vm/office/'; old='/tmp/office/snap/w31.raw'; new=VM+'c2.raw'; start=63; size=260*255*63-63
def chs(l):
    c=l//(255*63); h=(l//63)%255; q=l%63+1
    if c>1023: c,h,q=1023,254,63
    return bytes([h, q | ((c>>2)&0xC0), c&0xFF])
o=open(old,'rb'); mbr=bytearray(o.read(512)); o.seek(63*512); obs=o.read(512)
mbr[446:462]=b'\x80'+chs(start)+b'\x06'+chs(start+size-1)+struct.pack('<II',start,size)
f=open(new,'wb'); f.write(mbr); f.truncate((start+size)*512); f.close()
subprocess.run(['mformat','-T',str(size),'-h','255','-s','63','-c','64','-H',str(start),'-i',new+'@@%d'%(start*512),'::'],check=True)
f=open(new,'r+b'); f.seek(start*512); b=bytearray(f.read(512)); b[0:3]=obs[0:3]; b[3:11]=obs[3:11]; b[0x3e:512]=obs[0x3e:512]; b[0x24]=0x80; f.seek(start*512); f.write(b); f.truncate((start+size)*512+8225280); f.close()
print('sectors',struct.unpack('<I',b[32:36]),'fat',struct.unpack('<H',b[22:24]),'clus',b[13],'reserved',struct.unpack('<H',b[14:16]),'root',struct.unpack('<H',b[17:19]))
t=tempfile.mkdtemp(dir='/tmp/office'); os.environ['TZ']='Europe/Istanbul'
subprocess.run(['mcopy','-s','-m','-n','-i',old+'@@32256','::/',t+'/'],check=True)
print(os.listdir(t))
top=sorted(os.listdir(t), key=lambda n:(n not in ('NTLDR','NTDETECT.COM','BOOT.INI'), n))
print(top)
for n in top:
    subprocess.run(['mcopy','-s','-m','-o','-i',new+'@@32256',os.path.join(t,n),'::/'],check=True)
shutil.rmtree(t)
