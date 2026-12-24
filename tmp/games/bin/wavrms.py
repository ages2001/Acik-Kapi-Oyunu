"""wavrms.py FILE.wav [STEP s] [FROM TO]: loudness of each step and its strongest tones, left / right"""
import sys, numpy as np
b=open(sys.argv[1],'rb').read(); at=b.find(b'data'); ch=int.from_bytes(b[22:24],'little'); rate=int.from_bytes(b[24:28],'little')
n=(len(b)-at-8)//(2*ch)*ch; a=np.frombuffer(b[at+8:at+8+2*n],dtype='<i2').reshape(-1,ch).astype(float)
step=float(sys.argv[2]) if len(sys.argv)>2 else 1.0
t0=float(sys.argv[3]) if len(sys.argv)>3 else 0; t1=float(sys.argv[4]) if len(sys.argv)>4 else len(a)/rate
print('%d Hz, %d ch, %.1f s'%(rate,ch,len(a)/rate))
t=t0
while t<t1:
    x=a[int(t*rate):int((t+step)*rate)]
    if len(x)<512: break
    o=[]
    for c in range(ch):
        y=x[:,c]-x[:,c].mean(); r=np.sqrt((y*y).mean()); s=np.abs(np.fft.rfft(y*np.hanning(len(y)))); f=[]
        for k in range(4):
            i=int(s.argmax()); 
            if s[i]<=0: break
            f.append('%d'%round(i*rate/len(y))); s[max(0,i-3):i+4]=0
        o.append('%6.0f (%s)'%(r,' '.join(f)))
    print('%6.1f  %s'%(t,'   |  '.join(o))); t+=step
