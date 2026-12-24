# now.py - gdb: N samples of what the program PN does (module+offset chains).  VM, PN, N, OUT
import os, time, sys
src=open('/home/claude/sr/ntg.py').read(); src=src[:src.index("A = json.load(")]
os.environ['OUT']=os.environ.get('OUT','/tmp/apps/now.out'); exec(src)
import threading
n=0; k=0
while n<int(os.environ.get('N','5')) and k<200:
    k+=1; pc=reg('eip')
    if pc<0x80000000 and (not PN or PN in pname()):
        m=mods(); w('%s ebp=%x | %s'%(where(pc,m),reg('ebp'),chain(reg('esp'),m,1500,int(os.environ.get('MX','24'))))); n+=1
    def stop(): gdb.post_event(lambda: None); 
    t=threading.Timer(0.15, lambda: os.kill(os.getpid(), 2)); t.start()
    try: gdb.execute('continue', to_string=True)
    except KeyboardInterrupt: pass
    except gdb.error as e: pass
out.close(); gdb.execute('detach')
