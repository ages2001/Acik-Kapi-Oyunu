import socket, json, sys
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities')
for c in sys.argv[1:]: print(cmd('human-monitor-command', **{'command-line': c}).get('return', '').strip())
