#!/usr/bin/env python3
"""qsh.py N SECS PREFIX : N pictures, one every SECS seconds, each only kept when it differs from the one before; prints when"""
import subprocess,sys,time,os,hashlib
VM=os.environ['VM']; n,s,p=int(sys.argv[1]),float(sys.argv[2]),sys.argv[3]; last=None; t0=time.time()
for i in range(n):
    f='%s%02d.png'%(p,i); subprocess.run(['python3','/home/claude/sr/vm.py','shot',f],capture_output=True); h=hashlib.md5(open(f,'rb').read()).hexdigest()
    if h==last: os.unlink(f)
    else: print('%5.0f s %s'%(time.time()-t0,f))
    last=h; time.sleep(s)
