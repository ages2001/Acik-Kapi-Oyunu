# breakpoints on every place of a DLL that loads E_FAIL into a register; what is hit
import gdb,struct,os
n=int(os.environ.get('N','40')); sites=[int(x,16) for x in open('/tmp/net4/w/sites.txt').read().split()]
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/V/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/w/ef.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
import re
num={}; cnt={}
for x in sites:
    m=re.search(r'reakpoint (\d+)',gdb.execute("hbreak *0x%x"%(x),to_string=True)); num[x]=m.group(1)
out.write('%d sites\n'%len(sites)); out.flush(); k=0
while k<n:
    try: gdb.execute("continue",to_string=True)
    except (Exception,KeyboardInterrupt) as e: out.write('stop %s\n'%e); break
    k+=1; e=R('eip'); cnt[e]=cnt.get(e,0)+1
    if cnt[e]==int(os.environ.get("MX","3")) and e in num: gdb.execute('delete '+num[e])
    b=R('ebp'); ch=[]
    for _ in range(14):
        x,y=u32(b),u32(b+4)
        if not x or y is None: break
        ch.append('%x'%y); b=x
    if cnt[e] > 12: continue
    out.write('hit %x eax=%x chain %s\n'%(e,R('eax'),' '.join(ch))); out.flush()
gdb.execute("delete"); gdb.execute("detach"); out.close()
