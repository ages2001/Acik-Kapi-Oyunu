# gdb script: wait until the CPU is in user mode in the busy process, print modules' chain
import gdb, struct, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; gdb.execute("target remote %s/gdb.sock" % VM); inf=gdb.selected_inferior()
def rd(a,n):
    while n>0:
        try: return bytes(inf.read_memory(a,n))
        except Exception: n//=2
    return b''
def u32(a):
    b=rd(a,4); return struct.unpack('<I',b)[0] if len(b)==4 else 0
def reg(r): return int(gdb.parse_and_eval('$'+r))&0xffffffff
def peb(): return u32(reg('fs_base')+0x30)
def mods():
    r=[]; head=u32(peb()+0xc)+0xc; e=u32(head); k=0
    while e and e!=head and k<220:
        base=u32(e+0x18); ln=u32(e+0x2c)&0xffff
        if base: r.append((base,u32(base+u32(base+0x3c)+0x50),rd(u32(e+0x30),min(ln,80)).decode('utf-16le','replace')))
        e=u32(e); k+=1
    return sorted(r)
def where(a,m):
    for b,s,n in m:
        if b<=a<b+s: return '%s+%x'%(n,a-b)
    return None
N=int(os.environ.get('N','4')); done=0; tries=0
while done<N and tries<400:
    tries+=1
    eip=reg('eip')
    if eip<0x80000000:
        m=mods()
        if len(m)>5:
            sp=reg('esp'); blk=rd(sp,2400*4); r=[]
            for i in range(0,len(blk)-3,4):
                v=struct.unpack_from('<I',blk,i)[0]
                w=where(v,m)
                if not w: continue
                pre=rd(v-7,7)
                if len(pre)==7 and (pre[2]==0xe8 or (pre[5]==0xff and pre[6]&0x38==0x10) or (pre[4]==0xff and pre[5]&0x38==0x10) or (pre[1]==0xff and pre[2]&0x38==0x10)):
                    r.append('%x:%s'%(sp+i,w))
            print('--- eip',where(eip,m) or hex(eip),'fs',hex(reg('fs_base')),'esp',hex(sp)); print(' '.join(r[:90])); done+=1
            if done==1: print('MODS',' '.join('%s@%x'%(n,b) for b,s,n in m))
    # run a little
    gdb.execute("tbreak *0x7fffffff" if False else "echo ",to_string=True)
    for q in range(1):
        try: gdb.execute("stepi 97",to_string=True)
        except Exception as e: print(e); break
gdb.execute("detach")
