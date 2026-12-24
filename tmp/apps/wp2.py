import os
exec(open('/tmp/apps/ntg.py').read().split("A = json.load")[0])
base=int(os.environ['BASE'],16); S=int(os.environ['START'],16)
gdb.execute('hbreak *0x%x'%(base+S))
n=0
while True:
    gdb.execute('continue',to_string=True); n+=1
    if reg('eip')==base+S and PN in pname(): break
w('start reached after %d stops'%n)
esp=reg('esp'); w('regs '+' '.join('%s=%x'%(r,reg(r)) for r in ('eax','ebx','ecx','edx','esi','edi','ebp','esp')))
w('stack '+' '.join('%08x'%u32(esp+4*i) for i in range(12)))
gdb.execute('delete')
for x in os.environ['WA'].split(','): gdb.execute('watch *(unsigned int *)0x%s'%x)
for i in range(400):
    try: gdb.execute('continue',to_string=True)
    except Exception as e: w('stop %s'%e); break
    if PN not in pname(): continue
    m=mods(); w('eip %s  mem %s  eax %x ebx %x ecx %x edx %x esi %x edi %x'%(where(reg('eip'),m),' '.join('%08x'%u32(int(x,16)) for x in os.environ['WA'].split(',')),*[reg(r) for r in ('eax','ebx','ecx','edx','esi','edi')]))
    if any(u32(int(x,16))==0xff130098 for x in os.environ['WA'].split(',')):
        w('  chain '+chain(reg('esp'),m)[:900]); ebp=reg('ebp'); w('  frame '+' '.join('%d:%08x'%(4*i,u32(ebp+4*i)) for i in range(-24,10))); break
out.close(); gdb.execute('delete'); gdb.execute('detach')
