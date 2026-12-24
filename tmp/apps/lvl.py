import gdb, struct, os, re, signal
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; REPO=os.environ['REPO']; gdb.execute("target remote %s/gdb.sock" % VM); inf=gdb.selected_inferior()
os.environ['SYMS']=''
exec(open('/tmp/apps/sympart.py').read())
M={n.upper():b for b,z,n in mods()}
L=os.environ['BPS'].split()
for o in L:
    m,x=o.split('+'); gdb.Breakpoint('*0x%x'%(M[m.upper()]+int(x,16)),type=gdb.BP_HARDWARE_BREAKPOINT)
cnt={}
for k in range(int(os.environ.get('N','20'))):
    gdb.execute("continue",to_string=True); e=reg('eip'); sp=reg('esp')
    w=[n+'+%x'%(e-b) for n,b in M.items() if 0<=e-b<0x200000 and ('%s+%x'%(n,e-b)) in [q.upper().replace('+','+') if 0 else q.split('+')[0].upper()+'+'+q.split('+')[1] for q in L]]
    print('HIT',w or hex(e),'esp=%x eax=%x'%(sp,reg('eax')),flush=True)
gdb.execute("delete"); gdb.execute("detach")
