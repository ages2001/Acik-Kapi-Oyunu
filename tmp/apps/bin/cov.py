# cov.py - gdb: which of the addresses in FILE (first word of a line, hex) are reached; each breakpoint counts once (then deleted).  VM, FILE, OUT, SECS
import gdb, os, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; gdb.execute("target remote %s/gdb.sock"%VM); out=open(os.environ['OUT'],'w'); t0=time.time(); SECS=float(os.environ.get('SECS','20'))
bp={}
for l in open(os.environ['FILE']):
    a=int(l.split()[0],16)
    try: b=gdb.Breakpoint('*0x%x'%a, internal=True); b.silent=True; bp[a]=b
    except Exception: pass
while time.time()-t0<SECS and bp:
    gdb.execute("continue", to_string=True); pc=int(gdb.parse_and_eval('$eip'))&0xffffffff
    if pc in bp: out.write('%.2f %x\n'%(time.time()-t0,pc)); out.flush(); bp.pop(pc).delete()
    else: out.write('stop %x\n'%pc)
out.close(); gdb.execute("delete"); gdb.execute("detach")
