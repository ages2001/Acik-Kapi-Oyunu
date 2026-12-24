import re,subprocess,sys,urllib.parse,os
base='https://repo.msys2.org/mingw/mingw32/'
idx=open('idx.html').read()
files=[urllib.parse.unquote(x) for x in re.findall(r'href="([^"]+\.pkg\.tar\.(?:zst|xz))"',idx)]
def ver(s): return [int(x) if x.isdigit() else 0 for x in re.findall(r'\d+',s)]
def newest(name):
    c=[]
    for f in files:
        m=re.match(r'mingw-w64-i686-'+re.escape(name)+r'-([^-]+)-([^-]+)-any\.pkg',f)
        if m: c.append((ver(m.group(1)),ver(m.group(2)),f))
    return max(c)[2] if c else None
done={}; todo=sys.argv[1:]; skip={'python','cmake','pkgconf','tcl','tk','cc-libs','libwinpthread','libjpeg','icu-debug-libs','qt5-winextras'}
while todo:
    n=todo.pop(0)
    if n in done or n in skip: continue
    f=newest(n)
    if not f: print('none:',n); done[n]=None; continue
    p='f/'+f.replace('~','_')
    if not os.path.exists(p):
        r=subprocess.run(['curl','-sS','-f','-o',p,base+urllib.parse.quote(f)]); 
        if r.returncode: print('fail',f); done[n]=None; continue
    done[n]=f
    info=subprocess.run(['tar','-xOf',p,'.PKGINFO'],capture_output=True,text=True).stdout
    deps=[re.split('[<>=:]',l.split('= ',1)[1])[0] for l in info.splitlines() if l.startswith('depend = ')]
    print(n,os.path.getsize(p)//1024,'KB',' '.join(d.replace('mingw-w64-i686-','') for d in deps))
    todo+= [d.replace('mingw-w64-i686-','') for d in deps if d.startswith('mingw-w64-i686-')]
