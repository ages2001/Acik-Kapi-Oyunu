import subprocess,os,sys
e=dict(os.environ,ELECTRON_RUN_AS_NODE='1'); c=r'C:\PROGRA~1\MICROS~4\CODE.EXE'
for a in (['-v'],['-p','1+1'],['--bad-option']):
    p=subprocess.run([c]+a,env=e,stdout=subprocess.PIPE,stderr=subprocess.PIPE,stdin=subprocess.DEVNULL); print(a,hex(p.returncode),p.stdout,p.stderr); sys.stdout.flush()
