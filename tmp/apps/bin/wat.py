# wat.py - gdb: who writes to ADDR (hardware watchpoint); VM, ADDR, SECS, OUT
import gdb, os, time, struct
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; gdb.execute("target remote %s/gdb.sock"%VM); out=open(os.environ.get('OUT','/tmp/apps/wat.out'),'w'); t0=time.time(); SECS=float(os.environ.get('SECS','30'))
A=int(os.environ['ADDR'],16); gdb.Breakpoint('*(unsigned int*)0x%x'%A, gdb.BP_WATCHPOINT, gdb.WP_WRITE, internal=True)
from collections import Counter
c=Counter(); n=0; inf=gdb.selected_inferior()
while time.time()-t0<SECS and n<int(os.environ.get('MAXN','60')):
    gdb.execute("continue", to_string=True); n+=1
    pc=int(gdb.parse_and_eval('$eip'))&0xffffffff; sp=int(gdb.parse_and_eval('$esp'))&0xffffffff
    try: st=struct.unpack('<40I',bytes(inf.read_memory(sp,160)))
    except Exception: st=()
    c['%x <- %s'%(pc,' '.join('%x'%v for v in st if 0x31240000<=v<0x32300000 or 0x32600000<=v<0x33600000))[:200]]+=1
for k,v in c.most_common(12): out.write('%d %s\n'%(v,k))
out.close(); gdb.execute("delete"); gdb.execute("detach")
