"""gm.py: the game's own numbers, read from the guest's RAM (physical addresses of this session's snapshots)"""
import socket, json, re, struct, time
class G:
    H = 0x07022160
    def __init__(s):
        s.s = socket.socket(socket.AF_UNIX); s.s.connect('/home/claude/vm/games/q.sock'); s.f = s.s.makefile('rw'); s.f.readline(); s.cmd('qmp_capabilities')
    def cmd(s, ex, **a):
        s.f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); s.f.flush()
        while True:
            r = json.loads(s.f.readline())
            if 'return' in r or 'error' in r: return r
    def hmp(s, c): return s.cmd('human-monitor-command', **{'command-line': c}).get('return', '')
    def rd(s, a, n=1):
        o = []
        for l in s.hmp('xp /%ddw 0x%x' % (n, a)).splitlines():
            if ':' in l: o += [int(v) for v in l.split(':', 1)[1].split()]
        return o
    def loops(s): return s.rd(s.H - 4)[0]
    def timer(s): return s.rd(s.H - 16)[0]
    def cam(s): return s.rd(s.H + 64)[0]
