import sys,struct,numpy as np
d=open(sys.argv[1],'rb').read(); i=d.index(b'data')+8; a=np.frombuffer(d[i:i+(len(d)-i)//4*4],dtype='<i2').reshape(-1,2).astype(float); R=44100
act=np.abs(a).max(axis=1)>200; w=R//4; out=[]
for k in range(0,len(a)-w,w):
    s=a[k:k+w]; r=[]
    for c in (0,1):
        x=s[:,c]; rms=np.sqrt((x*x).mean())
        if rms<50: r.append('   -    '); continue
        f=np.abs(np.fft.rfft(x*np.hanning(w),8*w)); r.append('%4d Hz'%round(f.argmax()*R/(8*w)) + ' %5d'%rms)
    out.append((k/R,' | '.join(r)))
last=None
for t,s in out:
    if s!=last: print('%6.2f s  %s'%(t,s)); last=s
print('length %.1f s'%(len(a)/R))
