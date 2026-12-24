# DefWindowProcA/W calls with WM_SYSCOMMAND in one program: who calls
import gdb, json, os, struct
exec(open('/tmp/apps/ntg.py').read().split("A = json.load")[0])
A=json.load(open('/home/claude/sr/nt31api.json'))
class B(gdb.Breakpoint):
    def __init__(s,n,a): s.n=n; super().__init__('*0x%x'%a, gdb.BP_BREAKPOINT, internal=False); s.condition='*(unsigned int*)($esp+8)==0x112'
    def stop(s):
        if PN and PN not in pname(): return False
        sp=reg('esp'); m=mods(); a=[u32(sp+4*i) for i in range(6)]
        w('%s from %s hwnd=%x msg=%x w=%x l=%x'%(s.n,where(a[0],m),a[1],a[2],a[3],a[4])); w('   chain '+chain(sp,m,300,14)); return False
for n in ('DefWindowProcA','DefWindowProcW'):
    a=A.get('USER32!'+n.upper()); w('%s %s'%(n,hex(a) if a else a)); B(n,a)
gdb.execute('continue')
