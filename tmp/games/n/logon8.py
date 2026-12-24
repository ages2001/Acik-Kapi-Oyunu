# logon8.py : logs on at 800x600 (WINVBE): waits for the Welcome box, then for Program Manager to stand still
import subprocess, time, sys
from PIL import Image, ImageChops
V = ['python3', '/tmp/games/n/vm.py']
def shot():
    subprocess.run(V + ['shot', '/tmp/games/n/lg8.png'], capture_output=True)
    try: return Image.open('/tmp/games/n/lg8.png').convert('RGB')
    except Exception: return None
def welcome(im):
    if im is None or im.size[0] < 800: return False
    X, T, B = im.size[0] // 2, int(im.size[1] * 0.307), int(im.size[1] * 0.39)
    return sum(im.getpixel((x, T))[0] < 9 and 120 < im.getpixel((x, T))[2] < 142 for x in range(X - 120, X + 120, 10)) > 14 and min(im.getpixel((X + 100, B))) > 247
t = time.time()
while not welcome(shot()):
    if time.time() - t > 300: sys.exit('no logon screen')
    time.sleep(1.5)
time.sleep(2); subprocess.run(V + ['q', 'key', 'ctrl-alt-delete', 'wait', '5', 'type', 'rex', 'wait', '1', 'key', 'ret'], capture_output=True)
last = None; same = 0; t2 = time.time()
while same < 4 and time.time() - t2 < 60:
    time.sleep(2); im = shot(); same = same + 1 if last is not None and im is not None and im.size == last.size and not ImageChops.difference(im, last).getbbox() and not welcome(im) else 0; last = im
print('logged on after %.0f s' % (time.time() - t))
