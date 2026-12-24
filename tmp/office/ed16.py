import subprocess,re
p='/home/claude/out/office/STATUS.md'; s=open(p,encoding='utf-8').read()
now=subprocess.run(['date','+%Y-%m-%d %H:%M'],capture_output=True,text=True).stdout.strip()
s=re.sub(r'Updated: .*','Updated: '+now,s,count=1)
a=s.index("* **10:31: running since then"); b=s.index("* NOT done yet: the remaining packages",a)
s=s[:a]+"""* **10:31 to 11:25: 8 of 18 packages went in** (OfficeMUI, OfficeMUISet, ExcelMUI, OutlookMUI, PowerPointMUI, GrooveMUI, GrooveMUISet, InfoPathMUI), **the ninth, Proof.es (Spanish proofing tools), failed** at 11:24: Windows Installer could not register the type library in its translation DLL MSB1ESEN.DLL (error 1603, action RegisterTypeLibraries). Setup rolls everything back since then, which is what it should do. No crash. The cause is in RetroExtender (loading a DLL as a data file) and is being looked for now. Picture 09 shows the progress page.
"""+s[b:]
s=s.replace("* C: is a 2 GB copy of the usual w31.raw, D: the usual data disk","* C: is c4.raw, a 4 GB volume (CDISK=c4.raw in env.sh; made with mkc4.py from w31.raw, the 2 GB one before it), D: the usual data disk")
open(p,'w',encoding='utf-8').write(s)
