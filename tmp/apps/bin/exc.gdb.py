# exc.gdb.py - every exception that NTDLL hands to a program (NT 3.1); at an access violation that is not in SKIP: registers, code, stack.  VM, ADDR (KiUserExceptionDispatcher), SECS, MAX
import gdb, os, struct, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock" % os.environ['VM']); inf=gdb.selected_inferior(); r=lambda n: int(gdb.parse_and_eval('$'+n))&0xffffffff
def rd(a,n):
    try: return bytes(inf.read_memory(a,n))
    except Exception: return b''
def u(a,n): b=rd(a,4*n); return struct.unpack('<%dI'%(len(b)//4),b)
b=gdb.Breakpoint('*0x%x'%int(os.environ['ADDR'],16), gdb.BP_HARDWARE_BREAKPOINT, internal=True); t0=time.time(); n=0
while time.time()-t0<float(os.environ.get('SECS','500')) and n<int(os.environ.get('MAX','3')):
    gdb.execute("continue", to_string=True); sp=r('esp'); p=u(sp,2)
    if len(p)<2: continue
    e=u(p[0],8); c=u(p[1],0xcc//4)
    if len(e)<8: continue
    print('%s cr3 %08x code %08x at %08x info %x %x'%(time.strftime('%H:%M:%S'),r('cr3'),e[0],e[3],e[5],e[6]),flush=True)
    if e[0]!=0xc0000005 or len(c)<50 or e[3]==0x771a6d9d: continue
    n+=1; g=dict(zip(('edi','esi','ebx','edx','ecx','eax','ebp','eip','cs','fl','esp'),c[0x9c//4:0x9c//4+11])); print(' '.join('%s=%08x'%x for x in g.items()),flush=True)
    print('code',rd(g['eip']-16,16).hex(),'|',rd(g['eip'],16).hex())
    s=rd(g['esp'],3000); L=[]
    for i in range(0,len(s)-3,4):
        v=struct.unpack_from('<I',s,i)[0]
        if v<0x10000 or v>=0x80000000: continue
        q=rd(v-7,7)
        if len(q)==7 and (q[2]==0xe8 or q[5]==0xff and q[6]>>3&7==2 or q[4]==0xff and q[5]>>3&7==2 or q[1]==0xff and q[2]>>3&7==2 or q[0]==0xff and q[1]>>3&7==2): L.append('%x'%v)
    print('stack',' '.join(L[:60]),flush=True)
b.delete(); gdb.execute("detach")
