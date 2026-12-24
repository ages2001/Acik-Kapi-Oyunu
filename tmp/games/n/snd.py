# snd.py [SECONDS] : how loud the last seconds of the games VM's recording are, tenth by tenth of the span
import os,sys,array
f=sys.argv[2] if len(sys.argv)>2 else '/tmp/games/snd.wav'; s=float(sys.argv[1]) if len(sys.argv)>1 else 20; n=os.path.getsize(f); d=open(f,'rb'); k=int(s*44100)*4; d.seek(max(44,(n-44-k)//4*4+44)); a=array.array('h'); b=d.read(k); a.frombytes(b[:len(b)//4*4]); L=a[0::2]; w=max(1,len(L)//10)
print('recorded %.0f s in all; peaks of the last %.0f s:'%((n-44)/176400,s),[max(map(abs,L[i:i+w]),default=0) for i in range(0,w*10,w)])
