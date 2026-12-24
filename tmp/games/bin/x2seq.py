#!/usr/bin/env python3
"""x2seq.py NAME KEY[*HOLDms]:PICTURES ... : keys to the guest; after each waits until the game has drawn that many more pictures (counted in its trace), keeps a screenshot NAME_nn.png of every one"""
import subprocess,sys,time,re
V=['python3','/tmp/games/bin/vm.py']; S='/tmp/games/shots/'; N=sys.argv[1]; n=0
log=open('/tmp/games/t/%s.log'%N,'w',buffering=1)
def frames():
    subprocess.run(V+['get','D:\\XXL2\\X.TXT','/tmp/games/t/xs.txt'],capture_output=True)
    try: t=open('/tmp/games/t/xs.txt',errors='replace').read()
    except OSError: return 0,''
    i=t.rfind('process start D:\\XXL2\\GAMEMO'); L=[l for l in t[i:].splitlines() if 'frames in' in l]
    return sum(int(re.search(r'REXDX (\d+) frames',l).group(1)) for l in L), (t.splitlines() or [''])[-1]
for a in sys.argv[2:]:
    k,w=a.split(':'); h='700'
    if '*' in k: k,h=k.split('*')
    f0,_=frames()
    if k!='-': subprocess.run(V+['q','hmp','sendkey %s %s'%(k,h)],capture_output=True)
    print('%s  %s (%s ms), pictures so far %d'%(time.strftime('%H:%M:%S'),k,h,f0),file=log); last=f0; t0=time.time()
    while last<f0+int(w) and time.time()-t0<int(w)*150:
        time.sleep(6); f1,l=frames()
        if f1>last:
            last=f1; time.sleep(2); subprocess.run(V+['shot',S+'%s_%02d.png'%(N,n)],capture_output=True); print('%s    picture %d -> %s_%02d.png   %s'%(time.strftime('%H:%M:%S'),f1,N,n,l[:120]),file=log); n+=1
print('end',file=log)
