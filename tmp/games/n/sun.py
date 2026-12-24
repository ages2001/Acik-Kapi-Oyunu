import socket, json, time, sys, os
import numpy as np
from PIL import Image
s = socket.socket(socket.AF_UNIX); s.connect('/home/claude/vm/games/q.sock'); f = s.makefile('rw'); f.readline()
def cmd(ex, **a):
    f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); f.flush()
    while True:
        r = json.loads(f.readline())
        if 'return' in r or 'error' in r: return r.get('return', '')
cmd("qmp_capabilities")
def shot():
    cmd("screendump", filename='/tmp/games/n/sun.ppm'); return np.array(Image.open('/tmp/games/n/sun.ppm').convert('RGB'))
def find(a, y0=70):                                      # the densest patch of pure yellow and white
    m = ((a[:, :, 0] > 240) & (a[:, :, 1] > 240)).astype(np.float32); m[:y0] = 0; k = 12
    c = m[:480 // k * k, :640 // k * k].reshape(480 // k, k, -1, k).sum((1, 3)); i = int(c.argmax()); y, x = divmod(i, c.shape[1]); return c.max(), x * k + k // 2, y * k + k // 2
sys.path.insert(0, '/home/claude/sr')
import subprocess
t0 = time.time(); last = None
while time.time() - t0 < float(sys.argv[1]):
    v, x, y = find(shot())
    if v > 60: subprocess.run(['python3', '/home/claude/sr/qmp.py', '/home/claude/vm/games/q.sock', 'rclick', str(x), str(y)], capture_output=True); print(int(v), x, y, end=' | '); time.sleep(1)
    else: time.sleep(0.7)
print()
