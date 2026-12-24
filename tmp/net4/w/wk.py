# which functions of the CLR's debugger are run (names from the environment WK: rva=name,...)
import gdb,struct,os,time
W={int(x.split('=')[0],16)+(0x79e70000 if int(x.split('=')[0],16)<0x1000000 else 0):x.split('=')[1] for x in os.environ['WK'].split(',')}; n=int(os.environ.get('N','200'))
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/V/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/w/wk.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return 0
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
for x in W: gdb.execute("hbreak *0x%x"%x,to_string=True)
out.write('%d sites\n'%len(W)); out.flush(); k=0; t0=time.time(); RT={}; NR=os.environ.get('NORET','').split(',')
while k<n:
    try: gdb.execute("continue",to_string=True)
    except (Exception,KeyboardInterrupt) as e: out.write('stop %s\n'%e); break
    k+=1; e=R('eip'); s=R('esp')
    if e in RT: out.write('%5.1f      %s returns %x\n'%(time.time()-t0,RT[e],R('eax'))); out.flush(); continue
    if e not in W: out.write('? %x\n'%e); out.flush(); continue
    b=R('ebp'); ch=[]
    for _ in range(5):
        x,y=u32(b),u32(b+4)
        if not x: break
        ch.append('%x'%(y-0x79e70000 if 0x79e70000<=y<0x7a400000 else y)); b=x
    ev=u32(s+4); xt=' ev '+' '.join('%x'%u32(ev+4*i) for i in range(0,14)) if W[e].startswith('Handle') else ''
    if W[e].startswith('Handle') and u32(ev+4) in (0x213,0x21e,0x23c,0x217,0x201,0x23a,0x23b,0x20e): continue
    out.write('%5.1f %-34s ecx=%08x ret=%x args %s chain %s'%(time.time()-t0,W[e],R('ecx'),(u32(s)-0x79e70000)&0xffffffff,' '.join('%x'%u32(s+4*i) for i in range(1,6)),' '.join(ch))+xt+'\n'); out.flush()
    ra=u32(s)
    if W[e] not in NR and ra not in RT and ra not in W: RT[ra]=W[e]; gdb.execute('hbreak *0x%x'%ra,to_string=True)
gdb.execute("delete"); gdb.execute("detach"); out.close()
