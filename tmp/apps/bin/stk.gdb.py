# stk.gdb.py - at the first hit of ADDR: the registers and the return addresses on the stack (as "a call stands before it").  VM, ADDR, N (hit number), DEPTH
import gdb, os, struct, json
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock" % os.environ['VM']); inf=gdb.selected_inferior()
b=gdb.Breakpoint('*0x%x'%int(os.environ['ADDR'],16), gdb.BP_HARDWARE_BREAKPOINT, internal=True)
for i in range(int(os.environ.get('N','1'))): gdb.execute("continue", to_string=True)
print(gdb.execute("info registers", to_string=True)); esp=int(gdb.parse_and_eval('$esp'))&0xffffffff; n=int(os.environ.get('DEPTH','2048')); s=b''
while len(s)<n:
    try: s+=bytes(inf.read_memory(esp+len(s),64))
    except Exception: break
for i in range(0,len(s)-3,4):
    v=struct.unpack_from('<I',s,i)[0]
    if v<0x10000 or v>=0x80000000: continue
    try: c=bytes(inf.read_memory(v-7,7))
    except Exception: continue
    if c[2]==0xe8 or c[5]==0xff and c[6]>>3&7==2 or c[4]==0xff and c[5]>>3&7==2 or c[1]==0xff and c[2]>>3&7==2 or c[0]==0xff and c[1]>>3&7==2: print('%08x: %08x'%(esp+i,v))
b.delete(); gdb.execute("detach")
