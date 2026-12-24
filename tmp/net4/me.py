import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock"%os.environ['VMD'])
inf=gdb.selected_inferior(); out=open('/tmp/net4/me.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
gdb.execute("hbreak *0x766f4be8",to_string=True); out.write('set\n'); out.flush()
for k in range(200):
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    sp=R('esp'); b=R('ebx'); out.write('measure: struct %x data %s  %s\n   stack %s\n'%(b,hex(u32(b+0x14) or 0),' '.join('%x'%(u32(b+4*i) or 0) for i in range(6)),' '.join('%x'%(u32(sp+4*i) or 0) for i in range(420)))); out.flush()
out.close()
