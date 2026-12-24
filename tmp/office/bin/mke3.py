# d351.raw of the office worker: D: as it is + an extended partition with one FAT16 logical drive E: (255 heads, 63 sectors, 32 KB clusters)
import struct, subprocess, sys
img='/home/claude/vm/office/d351.raw'; ext=4177920; tot=260*255*63; start=ext+63; size=tot-63
def chs(l):
    c=l//(255*63); h=(l//63)%255; q=l%63+1
    if c>1023: c,h,q=1023,254,63
    return bytes([h, q | ((c>>2)&0xC0), c&0xFF])
f=open(img,'r+b'); f.truncate(ext*512); f.truncate((ext+tot)*512+8225280)
f.seek(446+16); f.write(b'\0'+chs(ext)+b'\x05'+chs(ext+tot-1)+struct.pack('<II',ext,tot))
m=bytearray(512); m[446:462]=b'\0'+chs(start)+b'\x06'+chs(start+size-1)+struct.pack('<II',63,size); m[510:512]=b'\x55\xaa'
f.seek(ext*512); f.write(m); f.close()
subprocess.run(['mformat','-v','OFFSRC','-T',str(size),'-h','255','-s','63','-c','64','-H',str(start),'-i',img+'@@%d'%(start*512),'::'],check=True)
f=open(img,'r+b'); f.seek(start*512); b=f.read(512)
print('sectors',struct.unpack('<I',b[32:36]),'hidden',struct.unpack('<I',b[28:32]),'fat',struct.unpack('<H',b[22:24]),'clus',b[13]); f.truncate((ext+tot)*512+8225280); f.close()
