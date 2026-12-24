"""play.py: quick mouse for my VM (one connection, the pointer's place is remembered).  import it, or: play.py sun SECONDS | click X Y ..."""
import socket, json, time, sys, os
import numpy as np
from PIL import Image
VM = os.environ.get('VM', '/home/claude/vm/games')
class P:
    def __init__(s):
        k = socket.socket(socket.AF_UNIX); k.connect(VM + '/q.sock'); s.f = k.makefile('rw'); s.f.readline(); s.cmd("qmp_capabilities"); s.home()
    def cmd(s, ex, **a):
        s.f.write(json.dumps({"execute": ex, "arguments": a}) + "\n"); s.f.flush()
        while True:
            r = json.loads(s.f.readline())
            if 'return' in r or 'error' in r: return r.get('return', '')
    def rel(s, dx, dy): s.cmd("input-send-event", events=[{"type": "rel", "data": {"axis": "x", "value": dx}}, {"type": "rel", "data": {"axis": "y", "value": dy}}]); time.sleep(0.012)
    def home(s):
        for n in range(40): s.rel(-100, -100)
        s.x = s.y = 0; time.sleep(0.2)
    def move(s, x, y):
        while s.x != x or s.y != y:
            dx = max(-4, min(4, x - s.x)); dy = max(-4, min(4, y - s.y)); s.rel(dx, dy); s.x += dx; s.y += dy
        time.sleep(0.1)
    def btn(s, down, b='left'): s.cmd("input-send-event", events=[{"type": "btn", "data": {"down": down, "button": b}}])
    def click(s, x, y, hold=0.12): s.move(x, y); s.btn(True); time.sleep(hold); s.btn(False); time.sleep(0.1)
    def shot(s, to=None):
        p = '/tmp/games/n/play%d.ppm' % os.getpid(); s.cmd("screendump", filename=p); im = Image.open(p).convert('RGB'); im.load(); os.unlink(p)
        if to: im.save(to)
        return np.array(im)
def bright(a, y0=70, k=12):                               # the densest patch of pure yellow and white: a sun
    m = ((a[:, :, 0] > 240) & (a[:, :, 1] > 240)).astype(np.float32); m[:y0] = 0; m[310:410] = 0
    c = m[:480 // k * k, :640 // k * k].reshape(480 // k, k, -1, k).sum((1, 3)); i = int(c.argmax()); y, x = divmod(i, c.shape[1]); return int(c.max()), x * k + k // 2, y * k + k // 2
if __name__ == '__main__':
    p = P(); a = sys.argv[1:]
    if a[0] == 'sun':
        t = time.time(); n = 0
        while time.time() - t < float(a[1]):
            v, x, y = bright(p.shot())
            if v > 60: p.click(x, y); n += 1; time.sleep(0.4)
            else: time.sleep(0.5)
        print(n, 'clicks')
    elif a[0] == 'click':
        for i in range(1, len(a) - 1, 2): p.click(int(a[i]), int(a[i + 1])); time.sleep(1)
