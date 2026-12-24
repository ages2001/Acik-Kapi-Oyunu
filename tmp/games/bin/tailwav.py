#!/usr/bin/env python3
"""tailwav.py SECONDS [OUT.wav]: loudness of the last seconds of the VM's recording, one character per 0.1 s (. silence)"""
import sys, os, struct
import numpy as np
p='/tmp/games/snd.wav'; t=float(sys.argv[1]); z=os.path.getsize(p); at=44; n=(z-at)//4; k=min(n,int(t*44100))
f=open(p,'rb'); f.seek(at+(n-k)*4); d=f.read(k*4); a=np.frombuffer(d,dtype='<i2').reshape(-1,2)
if len(sys.argv)>2: open(sys.argv[2],'wb').write(b'RIFF'+struct.pack('<I',36+len(d))+b'WAVEfmt '+struct.pack('<IHHIIHH',16,1,2,44100,176400,4,16)+b'data'+struct.pack('<I',len(d))+d)
w=4410; m=len(a)//w; r=np.array([np.sqrt((a[i*w:(i+1)*w].astype(np.float32)**2).mean()) for i in range(m)])
s=''.join('.' if v<20 else str(min(9,int(v/400))) for v in r)
print('recording %.1f s, the last %.1f:'%(n/44100,k/44100))
for i in range(0,len(s),100): print('%7.1f  %s'%((n-k)/44100+i/10,s[i:i+100]))
print('quiet tenths: %d of %d'%(s.count('.'),len(s)))
