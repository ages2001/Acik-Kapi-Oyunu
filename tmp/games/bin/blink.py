import socket, json, time, sys, zlib
from PIL import Image
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities'); hmp = lambda c: cmd('human-monitor-command', **{'command-line': c}).get('return')
print(hmp('loadvm ' + sys.argv[1])); cmd('cont'); t0 = time.time(); last = None; out = []; n = 0
while time.time() - t0 < float(sys.argv[2]):
    cmd('screendump', filename='/dev/shm/bl.ppm'); im = Image.open('/dev/shm/bl.ppm').convert('RGB').crop((300, 300, 345, 412)); im.load(); n += 1
    c = zlib.crc32(im.tobytes())
    if c != last:
        last = c; red = sum(1 for p in im.getdata() if p[0] > 200 and p[1] < 60 and p[2] < 60); out.append((round(time.time() - t0, 2), red))
        if red > 60: im.save('/tmp/games/bl_%d.png' % len(out))
cmd('stop'); print(n, 'looks'); print(out)
