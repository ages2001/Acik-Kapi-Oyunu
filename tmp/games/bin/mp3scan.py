# find chains of MPEG audio frames: mp3scan.py FILE [min frames]
import numpy as np,sys,mmap
KB=[[0,32,40,48,56,64,80,96,112,128,160,192,224,256,320],[0,8,16,24,32,40,48,56,64,80,96,112,128,144,160]]
HZ={3:(44100,48000,32000),2:(22050,24000,16000),0:(11025,12000,8000)}
def flen(b,i):
    if i+4>len(b) or b[i]!=0xff or (b[i+1]&0xe6)!=0xe2: return 0
    v=(b[i+1]>>3)&3; br=b[i+2]>>4; sr=(b[i+2]>>2)&3
    if v==1 or br in(0,15) or sr==3: return 0
    return (144000 if v==3 else 72000)*KB[v!=3][br]//HZ[v][sr]+((b[i+2]>>1)&1)
f=open(sys.argv[1],'rb'); b=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); N=len(b); W=1<<24; done=0
need=int(sys.argv[2]) if len(sys.argv)>2 else 12
for s in range(0,N,W):
    a=np.frombuffer(b[s:min(s+W+1,N)],dtype=np.uint8)
    for i in np.flatnonzero((a[:-1]==0xff)&((a[1:]&0xe6)==0xe2)):
        i=int(i)+s
        if i<done: continue
        j=i;n=0
        while True:
            l=flen(b,j)
            if not l: break
            j+=l;n+=1
        if n>=need:
            print('%d - %d: %d frames, header %s, before: %s'%(i,j,n,b[i:i+4].hex(),b[max(0,i-24):i].hex())); done=j
