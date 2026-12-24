#!/usr/bin/env python3
"""dyn.py : (static) names of system functions that stand as text in the games' programs - what they look up at run time - and DLL names"""
import sys,re,zipfile,io,json
src=open('/home/claude/out/gta/imps.py').read().split("z=zipfile.ZipFile(")[0]; g={}; exec(compile(src,'imps','exec'),g)
sys.argv=['x']; src=open('/home/claude/out/gta/chk.py').read().split("if __name__")[0]; c={}; exec(compile(src,'chk','exec'),c)
known={}
for d,fs in c['S']['xp'].items():
    for f in fs: known.setdefault(f,set()).add(d)
for f in c['dx']: known.setdefault(f,set()).add('rexdx')
U='/mnt/user-data/uploads/'
def exe(parts,name):
    z=zipfile.ZipFile(io.BufferedReader(g['Parts']([U+p for p in parts]),1<<20))
    return z.read(name)
F={'sa':(['GTA-SA-EK-399M_zip_2.001','GTA-SA-EK-399M_zip_2.002','GTA-SA-EK-399M_zip.003'],'GTA-SA-EK/gta_sa.exe'),'vc':(['GTA_Vice_City_299M_zip_2.%03d'%i for i in range(1,6)],'GTA Vice City/gta-vc.exe')}
for n,(p,f) in F.items():
    b=exe(p,f); d=json.load(open('/home/claude/out/gta/%s.json'%n))[f]['imports']; im={x for v in d.values() for x in v}
    s={m.group(0)[:-1].decode('latin-1') for m in re.finditer(rb'[A-Za-z_][A-Za-z0-9_]{5,60}\0',b)}
    dl={m.group(0)[:-1].decode('latin-1') for m in re.finditer(rb'[A-Za-z0-9_]{2,20}\.(?:dll|DLL|drv|ocx)\0',b)}
    r=sorted(x for x in s if x in known and x not in im and re.search('[A-Z]',x) and re.search('[a-z]',x))
    print('==',n,len(s),'texts; looked up at run time (names of system functions):',len(r)); print(' '.join('%s'%x for x in r)); print('DLL names:',sorted(dl))
