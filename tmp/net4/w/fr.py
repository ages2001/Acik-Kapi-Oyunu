import gdb,struct,os,time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/V/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/w/wk.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return 0
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
A=int(os.environ['ADDR'],16); gdb.execute("hbreak *0x%x"%A,to_string=True); out.write('1 site\n'); out.flush(); n=0; k=0
while n<6 and k<3000:
    try: gdb.execute("continue",to_string=True)
    except (Exception,KeyboardInterrupt) as e: out.write('stop %s\n'%e); break
    k+=1; s=R('esp'); r=u32(s+8); q=[struct.unpack('<i',struct.pack('<I',u32(r+4*i)))[0] for i in range(4)]
    if not(q[0]==0 and q[2]==5 and q[3]-q[1]==5 and q[1]>100): continue
    b=R('ebp'); ch=['%x'%(u32(s)-0x3b220000)]
    for _ in range(8):
        x,y=u32(b),u32(b+4)
        if not x: break
        ch.append('%x'%(y-0x3b220000)); b=x
    n+=1; out.write('FillRect %s msenv+%s\n'%(q,' '.join(ch))); out.flush()
gdb.execute("delete"); gdb.execute("detach"); out.close()
