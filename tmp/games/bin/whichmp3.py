# which of the MP3s is in the recording, and does it run through without a gap? whichmp3.py REC.wav FILES...
import sys,subprocess,numpy as np
sys.path.insert(0,'/home/claude/wt/games/tools')
from sndcmp import load
r,a=load(sys.argv[1]); m=a.mean(axis=1); L=1<<15
def find(x,y,Y,M):
    c=np.fft.irfft(Y*np.conj(np.fft.rfft(x,M)),M)[:len(y)-len(x)]
    i=int(c.argmax()); w=y[i:i+len(x)]; return i,float(np.dot(x,w)/np.sqrt(np.dot(x,x)*np.dot(w,w)+1))
best=[]
at=len(m)//2
for f in sys.argv[2:]:
    p=subprocess.run(['ffmpeg','-v','error','-i',f,'-t','400','-f','s16le','-ac','1','-ar','44100','-'],capture_output=True).stdout
    y=np.frombuffer(p,dtype='<i2').astype(np.float32)
    if len(y)<L*2: continue
    M=1<<(len(y)+L).bit_length(); Y=np.fft.rfft(y,M)
    i,c=find(m[at:at+L].astype(np.float32),y,Y,M); best.append((c,f,i))
best.sort(reverse=True)
for c,f,i in best[:3]: print('%.3f %s at %.2f s'%(c,f,i/44100))
f=best[0][1]
p=subprocess.run(['ffmpeg','-v','error','-i',f,'-t','400','-f','s16le','-ac','1','-ar','44100','-'],capture_output=True).stdout
y=np.frombuffer(p,dtype='<i2').astype(np.float32); M=1<<(len(y)+L).bit_length(); Y=np.fft.rfft(y,M)
o=[]
for s in range(0,len(m)-L,L):
    i,c=find(m[s:s+L].astype(np.float32),y,Y,M); o.append((s,i-s,c))
last=None
for s,d,c in o:
    if d!=last: print('from %.2f s of the recording: file position + %d samples (match %.3f)'%(s/44100,d,c)); last=d
print('average match %.3f over %d pieces'%(np.mean([c for _,_,c in o]),len(o)))
