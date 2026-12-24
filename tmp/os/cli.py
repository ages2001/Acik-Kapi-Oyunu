import socket,json,sys,time,re,collections
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def cmd(o):
    f.write(json.dumps(o)+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
def hmp(c): return cmd({"execute":"human-monitor-command","arguments":{"command-line":c}})
def words(a,n):
    t=hmp('x /%dwx 0x%x'%(n,a)); return [int(x,16) for x in re.findall(r'0x([0-9a-f]{8})',t)]
n=int(sys.argv[1])
for i in range(n):
    cmd({"execute":"stop"})
    r=hmp('info registers'); g=lambda k:int(re.search(k+r'=([0-9a-f]+)',r).group(1),16)
    e,sp,bp,cr3=g('EIP'),g('ESP'),g('EBP'),g('CR3')
    print('EIP %08x ESP %08x EBP %08x CR3 %08x EAX %08x EBX %08x ECX %08x EDX %08x ESI %08x EDI %08x'%(e,sp,bp,cr3,g('EAX'),g('EBX'),g('ECX'),g('EDX'),g('ESI'),g('EDI')))
    if e>=0xc0000000:
        w=words(sp,64); print('  stk',' '.join('%x'%x for x in w if 0xc0000000<=x<0xc1000000)[:400])
        w=words(bp,16)
        if len(w)>13: print('  cli edi %08x esi %08x ebp %08x ebx %08x edx %08x ecx %08x eax %08x err %08x eip %08x cs %08x efl %08x esp %08x ss %08x'%(w[0],w[1],w[2],w[4],w[5],w[6],w[7],w[8],w[9],w[10],w[11],w[12],w[13]))
    cmd({"execute":"cont"}); time.sleep(0.1)
