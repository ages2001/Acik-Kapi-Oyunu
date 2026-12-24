# gdb script: BPS="off off" in REXSHIM: at each hit print the time-ordered stack strings
import gdb, struct, os, re
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; REPO=os.environ['REPO']; gdb.execute("target remote %s/gdb.sock" % VM); inf=gdb.selected_inferior()
os.environ['SYMS']=''
exec(open('/tmp/apps/sympart.py').read())
def txt(a):
    b=rd(a,160)
    if len(b)<4: return ''
    if b[1]==0 and 32<=b[0]<127:
        t=b.decode('utf-16le','replace').split('\0')[0]
    else: t=b.split(b'\0')[0].decode('latin1')
    return t if len(t)>2 and all(32<=ord(c)<127 for c in t) else ''
base=[b for b,z,n in mods() if n.upper()=='REXSHIM.DLL'][0]
for o in os.environ['BPS'].split(): gdb.Breakpoint('*0x%x'%(base+int(o,16)),type=gdb.BP_HARDWARE_BREAKPOINT)
for k in range(int(os.environ.get('N','12'))):
    gdb.execute("continue",to_string=True)
    e=reg('eip'); sp=reg('esp'); bp=reg('ebp')
    s=[]
    for q in range(0,int(os.environ.get('NW','80'))):
        v=u32(sp+4*q)
        if v>0x10000:
            t=txt(v)
            if t: s.append('+%x %r'%(4*q,t[:80]))
    print('HIT %x eax=%x ebx=%x ecx=%x edx=%x esi=%x edi=%x esp=%x'%(e-base,reg('eax'),reg('ebx'),reg('ecx'),reg('edx'),reg('esi'),reg('edi'),sp),' | '.join(s[:12]))
gdb.execute("delete"); gdb.execute("detach")
