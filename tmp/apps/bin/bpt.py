# bpt.py - gdb: hits of addresses with a register or memory word (env: VM, BPS="0xADDR:expr;0xADDR:expr", OUT, SECS)
import gdb, os, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; gdb.execute("target remote %s/gdb.sock"%VM); out=open(os.environ.get('OUT','/tmp/apps/bpt.out'),'w'); t0=time.time(); SECS=float(os.environ.get('SECS','60'))
ex={}
for x in os.environ['BPS'].split(';'):
    a,_,e=x.partition(':'); a=int(a,16); ex[a]=e; b=gdb.Breakpoint('*0x%x'%a, gdb.BP_HARDWARE_BREAKPOINT, internal=True); b.silent=True
last=None; n=0; k=0; M=int(os.environ.get('MAXN','3000'))
def stop(ev=None): pass
while time.time()-t0<SECS and n<M:
    try: gdb.execute("continue", to_string=True)
    except gdb.error as e: out.write('gdb: %s\n'%e); break
    pc=int(gdb.parse_and_eval('$eip'))&0xffffffff
    if pc not in ex: out.write('stop at %x\n'%pc); break
    v=''
    if ex[pc]:
        try: v=' '.join('%x'%(int(gdb.parse_and_eval(q))&0xffffffff) for q in ex[pc].split(','))
        except gdb.error as e: v=str(e)
    l='%x %s'%(pc,v)
    if l!=last:
        if k: out.write('   x%d\n'%(k+1))
        out.write('%.2f %s\n'%(time.time()-t0,l)); out.flush(); k=0; n+=1
    else: k+=1
    last=l
out.close(); gdb.execute("delete"); gdb.execute("detach")
