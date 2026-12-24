import gdb, struct, os, re
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; REPO=os.environ['REPO']; gdb.execute("target remote %s/gdb.sock" % VM); inf=gdb.selected_inferior()
os.environ['SYMS']=''
exec(open('/tmp/apps/sympart.py').read())
def hx(a,n):
    b=rd(a,n)
    for i in range(0,len(b),16):
        r=b[i:i+16]; print('%08x  %s  %s'%(a+i,' '.join('%02x'%c for c in r),''.join(chr(c) if 32<=c<127 else '.' for c in r)))
bp=0x143cdd4; e=u32(bp-4); print('entry %x'%e)
hx(e-0x100,0x240)
print('heap'); h=0xaa0000; hx(h,0x98)
print('lists')
for n in range(0,128):
    a=h+0x98+8*n; f=u32(a); b=u32(a+4)
    if f!=a: print(n,'%x %x'%(f,b),end=' ; ')
print()
gdb.execute("detach")
