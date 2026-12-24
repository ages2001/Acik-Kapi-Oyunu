import gdb,struct,os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock"%os.environ['VMD'])
inf=gdb.selected_inferior(); out=open('/tmp/net4/exc.out','w')
def u32(a):
    try: return struct.unpack('<I',bytes(inf.read_memory(a,4)))[0]
    except Exception: return None
R=lambda x:int(gdb.parse_and_eval("$"+x))&0xffffffff
gdb.execute("hbreak *0x%x"%int(os.environ['KIU'],16),to_string=True); out.write('set\n'); out.flush()
while 1:
    try: gdb.execute("continue",to_string=True)
    except Exception as e: out.write('stop %s\n'%e); break
    sp=R('esp'); er,cx=u32(sp),u32(sp+4)
    if not er or not cx: continue
    code=u32(er); ad=u32(er+12)
    if ad==0x77888987 or code in (0xe06d7363,0xe0434f4d,0x40010006,0x406d1388): continue
    teb=u32(0x7ffde018); g=dict(zip(('edi','esi','ebx','edx','ecx','eax','ebp','eip','cs','efl','esp'),[u32(cx+0x9c+4*i) for i in range(11)]))
    out.write('code %x at %x info %s %s  %s pid %s\n'%(code,ad,hex(u32(er+0x14) or 0),hex(u32(er+0x18) or 0),' '.join('%s=%x'%(k,v or 0) for k,v in g.items()),hex(u32((teb or 0)+0x20) or 0)))
    if code!=0xc0000037 or 1: out.write('   stack '+' '.join('%x'%(u32(g['esp']+4*i) or 0) for i in range(80))+'\n')
    out.flush()
out.close()
