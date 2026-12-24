import gdb,struct,os,sys
exec(open('/tmp/apps/ntg.py').read().split("A = json.load")[0])
W=[int(x,16) for x in os.environ['WA'].split(',')]; VAL=int(os.environ['VAL'],16)
for a in W: gdb.execute('watch *(unsigned int *)0x%x'%a)
n=0; import time; t0=time.time()
while n<2000000 and time.time()-t0<float(os.environ.get('TMAX','200')):
    try: gdb.execute('continue',to_string=True)
    except Exception as e: w('stop %s'%e); break
    n+=1
    hit=[a for a in W if u32(a)==VAL]
    if hit and (not PN or PN in pname()):
        m=mods(); w('hit %x eip %s esp %x after %d stops'%(hit[0],where(reg('eip'),m),reg('esp'),n))
        w('  eax %x ebx %x ecx %x edx %x esi %x edi %x ebp %x'%tuple(reg(r) for r in ('eax','ebx','ecx','edx','esi','edi','ebp')))
        w('  chain '+chain(reg('esp'),m)); w('  mem '+' '.join('%08x'%u32(W[0]-32+4*i) for i in range(24)))
        ebp=reg('ebp'); w('  frame '+' '.join('%x:%08x'%(4*i,u32(ebp+4*i)) for i in range(-20,10)))
        break
w('stops %d'%n); out.close(); gdb.execute('delete'); gdb.execute('detach')
