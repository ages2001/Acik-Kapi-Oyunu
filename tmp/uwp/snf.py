import array,math,cmath,sys
d=open(sys.argv[1],'rb').read()[44:]; a=array.array('h'); a.frombytes(d[:len(d)//4*4]); n=len(a)//2; print('seconds',n//44100)
def fft(x):
    n=len(x)
    if n==1: return x
    e=fft(x[::2]); o=fft(x[1::2]); r=[0]*n
    for k in range(n//2): t=cmath.exp(-2j*math.pi*k/n)*o[k]; r[k]=e[k]+t; r[k+n//2]=e[k]-t
    return r
for s in [int(v) for v in sys.argv[2].split(',')]:
    if (s+1)*44100>n: continue
    w=[a[2*(s*44100+i)]*(0.5-0.5*math.cos(2*math.pi*i/8192)) for i in range(8192)]; m=[abs(z) for z in fft(w)[:4096]]; tot=sum(v*v for v in m) or 1; top=sorted(range(1,4096),key=lambda k:-m[k])[:6]
    z=sum(1 for i in range(44100) if a[2*(s*44100+i)]==0); p=[a[2*(s*44100+i)] for i in range(0,44100)]
    print(s,'strongest',[int(k*44100/8192) for k in top],'below 5 kHz %.3f'%(sum(v*v for v in m[:930])/tot),'zeros',z,'peak',max(map(abs,p)))
