# gdbw.py DLL TIMEOUT GDBSCRIPT : waits until a process of my prefix has DLL mapped, attaches gdb with the script (BASE = its address)
import sys,os,time,glob,subprocess
dll,tmo,scr=sys.argv[1].lower(),float(sys.argv[2]),sys.argv[3]
t=time.time()
while time.time()-t<tmo:
    for p in glob.glob('/proc/[0-9]*/maps'):
        pid=p.split('/')[2]
        try:
            m=open(p).read()
            if dll not in m.lower(): continue
            e=open('/proc/%s/environ'%pid).read()
        except OSError: continue
        if '/tmp/uwp/wpfx' not in e: continue
        os.kill(int(pid),19)
        l=[x for x in m.splitlines() if dll in x.lower()][0]; base=int(l.split('-')[0],16)
        print('pid',pid,l[:120]); s=open(scr).read().replace('BASE',hex(base)); open('/tmp/uwp/g.gdb','w').write(s)
        subprocess.run(['timeout','60','gdb','-q','-batch','-p',pid,'-x','/tmp/uwp/g.gdb']); sys.exit()
    time.sleep(0.002)
print('not seen')
