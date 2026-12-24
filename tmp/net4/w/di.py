import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/V/gdb.sock")
inf=gdb.selected_inferior(); out=open('/tmp/net4/w/di.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
def us(a):
    n=u32(a); p=u32(a+4)
    try: return bytes(inf.read_memory(p,n&0xffff)).decode('utf-16le')
    except Exception as e: return '?%s'%e
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
gdb.execute("hbreak *0x771a64e7",to_string=True); gdb.execute("hbreak *0x771a64da",to_string=True); out.write('set\n'); out.flush(); n=0
while n<60:
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    n+=1; b=R('ebx'); e=R('eip')
    out.write('%s base=%x entry=%x %s\n'%('CALL' if e==0x771a64da else 'FAIL',u32(b+0x18) or 0,R('edi'),us(b+0x24))); out.flush()
gdb.execute("delete"); gdb.execute("detach"); out.close()
