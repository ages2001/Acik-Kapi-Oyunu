import sys,re,subprocess
sys.path.insert(0,'/home/claude/wt/os/tools'); import mkbulk
from mkbulk import *
pro=prototypes(); names=sorted(pro)
src="#define _WIN32_WINNT 0x0A00\n#define WINVER 0x0A00\n#define _WIN32_IE 0x0A00\n#define SECURITY_WIN32\n#define COBJMACROS\n"
us=[h for h in HEADERS if subprocess.run(["i686-w64-mingw32-gcc","-E","-x","c","-"],input=src+"#include <%s>\n"%h,capture_output=True,text=True).returncode==0]
for k in range(12):
    c=src+"".join("#include <%s>\n"%h for h in us)+"void *volatile T;\n"+"".join("#undef %s\nvoid u%d(void){T=(void*)%s;}\n"%(n,i,n) for i,n in enumerate(names))
    open('/tmp/os/pc/a.c','w').write(c)
    r=subprocess.run(["i686-w64-mingw32-gcc","-w","-fmax-errors=0","-c","/tmp/os/pc/a.c","-o","/tmp/os/pc/a.o"],capture_output=True,text=True)
    bad=set(re.findall(r"error: [\u2018'](\w+)[\u2019']",r.stderr))
    print(k,r.returncode,len(names),len(bad),file=sys.stderr)
    if r.returncode==0: break
    if not bad: print(r.stderr[:2000]); break
    names=[n for n in names if n not in bad]
o=subprocess.run(["i686-w64-mingw32-nm","/tmp/os/pc/a.o"],capture_output=True,text=True).stdout
h={m.group(1):int(m.group(2)) for m in re.finditer(r" U (?:__imp__|_)(\w+?)@(\d+)$",o,re.M)}
print(len(h),'sizes from headers')
for d in DLLS:
    for n,s in stdcall_sizes(d).items():
        if n in h and h[n]!=s: print(d,n,'library',s,'header',h[n])
