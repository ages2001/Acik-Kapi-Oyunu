# flash.py SNAP|- SECS : while the guest runs, count pictures in which Mario (reds and skin colours in his box) is to be seen
import socket, json, time, sys, zlib
from PIL import Image
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r
cmd('qmp_capabilities'); hmp = lambda c: cmd('human-monitor-command', **{'command-line': c}).get('return')
if sys.argv[1] != '-': print(hmp('loadvm ' + sys.argv[1]))
box = (296, 330, 344, 412) if len(sys.argv) < 4 else tuple(int(v) for v in sys.argv[3].split(','))
cmd('cont'); t0 = time.time(); last = None; seq = []; k = 0
while time.time() - t0 < float(sys.argv[2]):
    cmd('screendump', filename='/dev/shm/fl.ppm'); im = Image.open('/dev/shm/fl.ppm').convert('RGB'); c = zlib.crc32(im.tobytes())
    if c == last: continue
    last = c; b = im.crop(box); k += 1; n = sum(1 for p in b.get_flattened_data() if p in ((255, 255, 255), (255, 0, 0), (192, 192, 192))); seq.append(n)
    if k <= 12: b.save('/tmp/games/fl%d.png' % k)
cmd('stop'); print(len(seq), 'pictures', seq[:200])
