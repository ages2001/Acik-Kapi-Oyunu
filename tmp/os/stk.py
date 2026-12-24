import socket,json,sys,time,os
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
def hmp(c):
    f.write(json.dumps({"execute":"human-monitor-command","arguments":{"command-line":c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: return r['return']
a,n=int(sys.argv[1],16),int(sys.argv[2],16)
for i in range(400):
    r=hmp('memsave 0x%x 0x%x "/tmp/os/stk.bin"'%(a,n))
    if not r.strip(): print('ok after',i); break
    time.sleep(0.02)
else: print(r)
