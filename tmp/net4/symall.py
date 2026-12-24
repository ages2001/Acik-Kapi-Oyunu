import re,subprocess,sys
t=sys.stdin.read()
for mod,d,p in (('clr.dll','/tmp/net4/x/clr.dll','/tmp/net4/clr.pdb'),('mscorsvc.dll','/tmp/net4/svc/mscorsvc.dll','/tmp/net4/svc/mscorsvc.pdb'),('mscorsvw.exe','/tmp/net4/svc/mscorsvw.exe','/tmp/net4/svc/mscorsvw.pdb'),('ngen.exe','/tmp/net4/svc/ngen.exe','/tmp/net4/svc/ngen.pdb')):
    e=re.escape(mod); offs=re.findall(e+r'\+([0-9a-f]+)',t)
    if not offs: continue
    o=subprocess.run(['python3','/home/claude/sr/sym.py',d,p,'M'],input='\n'.join('M+'+x for x in offs)+'\n',capture_output=True,text=True).stdout.split('\n'); it=iter(o)
    t=re.sub(e+r'\+[0-9a-f]+(\([^)]*\))?',lambda m:mod.split('.')[0]+'!'+next(it),t)
print(t)
