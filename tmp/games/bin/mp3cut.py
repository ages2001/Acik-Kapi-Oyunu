# cut MP3 streams out of a file: mp3cut.py FILE OUTDIR [min frames]
import mmap,re,sys,os
KB=[[0,32,40,48,56,64,80,96,112,128,160,192,224,256,320],[0,8,16,24,32,40,48,56,64,80,96,112,128,144,160]]
HZ={3:(44100,48000,32000),2:(22050,24000,16000),0:(11025,12000,8000)}
def flen(b,i):
    if i+4>len(b) or b[i]!=0xff or (b[i+1]&0xe6)!=0xe2: return 0
    v=(b[i+1]>>3)&3; br=b[i+2]>>4; sr=(b[i+2]>>2)&3
    if v==1 or br in(0,15) or sr==3: return 0
    return (144000 if v==3 else 72000)*KB[v!=3][br]//HZ[v][sr]+((b[i+2]>>1)&1)
f=open(sys.argv[1],'rb'); b=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
at=0; n=0
while True:
    i=b.find(b'ID3',at)
    if i<0: break
    if b[i+3] not in(2,3,4) or b[i+4]>4 or max(b[i+6:i+10])>127: at=i+3; continue
    s=i; j=i+10+(b[i+6]<<21|b[i+7]<<14|b[i+8]<<7|b[i+9])
    k=0
    while j<len(b) and k<4096 and not flen(b,j): j+=1; k+=1
    fr=0; h=b[j:j+4]
    while True:
        l=flen(b,j)
        if not l: break
        j+=l; fr+=1
    print('%d: tag at %d, frames from %d, %d frames, ends %d, header %s'%(n,s,j,fr,j,h.hex()))
    if fr>100:
        open(os.path.join(sys.argv[2],'m%02d.mp3'%n),'wb').write(b[s:j])
    n+=1; at=max(j,i+3)
