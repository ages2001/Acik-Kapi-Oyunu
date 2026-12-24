import socket,json,sys
s=socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/os/q.sock'); f=s.makefile('rw')
f.readline(); f.write('{"execute":"qmp_capabilities"}\n'); f.flush(); f.readline()
for c in sys.argv[1:]:
    f.write(json.dumps({"execute":"human-monitor-command","arguments":{"command-line":c}})+'\n'); f.flush()
    while True:
        r=json.loads(f.readline())
        if 'return' in r: print(r['return']); break
