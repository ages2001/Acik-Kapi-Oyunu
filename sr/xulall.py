import re,subprocess,sys
t=[];cur=None
for l in open('/tmp/ff.thr'):
    if l.startswith('-- thread'): cur=[l.split()[2],'',[]]; t.append(cur)
    elif cur is not None:
        if 'eip' in l and not cur[1]: cur[1]=l.strip()[:110]
        m=re.search(r'XUL\.DLL\+([0-9a-f]+)',l,re.I)
        if m:
            a='%x'%(int(m.group(1),16)-1)
            if a not in cur[2]: cur[2].append(a)
A=sorted({a for x in t for a in x[2][:40]},key=lambda a:int(a,16))
o=subprocess.run(['python3','-I','/home/claude/sr/mozsym.py','xul.pdb','19BA147F45D50C654C4C44205044422E1','xul.sym']+A,capture_output=True,text=True).stdout
S={}
for l in o.splitlines():
    if l[0]!=' ':
        a,_,r=l.partition(' ')
        if '? []' not in r: S[a]=r
n=int(sys.argv[1])
for x in t:
    print('--',x[0],x[1]); 
    for a in [a for a in x[2] if a in S][:n]: print('     ',S[a][:130])
