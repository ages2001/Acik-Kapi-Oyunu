import subprocess,sys,os,shutil
B='/home/claude/86box/pk/root/mingw32/bin'; todo=sys.argv[1:]; seen={}
low={f.lower():f for f in os.listdir(B)}
while todo:
    f=todo.pop()
    o=subprocess.run(['i686-w64-mingw32-objdump','-p',f],capture_output=True,text=True).stdout
    for l in o.splitlines():
        if 'DLL Name:' in l:
            d=l.split('DLL Name:')[1].strip()
            if d.lower() in seen: continue
            if d.lower() in low: seen[d.lower()]=1; p=B+'/'+low[d.lower()]; shutil.copy(p,'.'); todo.append(low[d.lower()])
            else: seen[d.lower()]=0
print('system:',' '.join(k for k,v in seen.items() if not v))
