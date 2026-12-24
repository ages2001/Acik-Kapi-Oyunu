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
gdb.execute("hbreak *0x771a64e7",to_string=True); gdb.execute("hbreak *0x771a64da",to_string=True); out.write('set\n'); out.flush(); n=0; mb=0
while n<90:
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    n+=1; b=R('ebx'); e=R('eip'); nm=us(b+0x24)
    out.write('%s base=%x entry=%x %s\n'%('CALL' if e==0x771a64da else 'FAIL',u32(b+0x18) or 0,R('edi'),nm)); out.flush()
    if nm.lower().endswith('mscoree.dll'): mb=u32(b+0x18)
    if e==0x771a64da and 'CUSTOM' in nm.upper():
        gdb.execute("delete")
        for x in os.environ['PTS'].split(','):
            m,x=x[0],int(x[1:],16); x+= mb if m=='r' else 0x79e70000 if m=='w' else u32(b+0x18) if m=='c' else 0
            gdb.execute("hbreak *0x%x"%x,to_string=True)
        for k in range(14):
            gdb.execute("continue",to_string=True); e=R('eip')
            out.write('at %x (ree+%x, wks+%x) eax=%08x ebx=%08x ecx=%08x edi=%08x esp=%08x [%s]\n'%(e,e-mb,e-0x79e70000,R('eax'),R('ebx'),R('ecx'),R('edi'),R('esp'),' '.join('%x'%(u32(R('esp')+4*i) or 0) for i in range(8)))); out.flush()
            if e==0x771a64e7: break
        break
gdb.execute("delete"); gdb.execute("detach"); out.close()
