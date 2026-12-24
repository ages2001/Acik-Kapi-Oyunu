# makes e.raw: one FAT16 partition, 255 heads, 63 sectors, 32 KB clusters (office worker's source disk)
import struct, subprocess, sys
img='/home/claude/vm/office/e.raw'; start=63; size=260*255*63
def chs(l):
    c=l//(255*63); h=(l//63)%255; q=l%63+1
    if c>1023: c,h,q=1023,254,63
    return bytes([h, q | ((c>>2)&0xC0), c&0xFF])
m=bytearray(512); m[446:462]=b'\0'+chs(start)+b'\x06'+chs(start+size-1)+struct.pack('<II',start,size); m[510:512]=b'\x55\xaa'; m[440:444]=b'\x31\x45\x58\x52'
f=open(img,'wb'); f.write(m); f.truncate((start+size)*512); f.close()
subprocess.run(['mformat','-v','OFFSRC','-T',str(size),'-h','255','-s','63','-c','64','-H',str(start),'-i',img+'@@%d'%(start*512),'::'],check=True)
f=open(img,'r+b'); f.seek(start*512); b=f.read(512)
print('sectors',struct.unpack('<I',b[32:36]),'hidden',struct.unpack('<I',b[28:32]),'fat',struct.unpack('<H',b[22:24]),'clus',b[13]); f.truncate(size*512+start*512+8225280); f.close()
