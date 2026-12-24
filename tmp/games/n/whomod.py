# whomod.py TEB ADDR... : the module an address lies in (looks for the MZ header below it in the thread's process), with its export name
import sys, re, os, struct, time
sys.argv, A = [sys.argv[0], sys.argv[1], '0'], [int(x, 16) for x in sys.argv[2:]]
exec(open('/tmp/games/n/livestk.py').read().split("teb = int")[0])
teb = int(sys.argv[1], 16); t0 = time.time()
while time.time() - t0 < 40:
    cmd('stop'); t = H('info registers'); g = lambda p: int(re.search(p, t).group(1), 16)
    if int(re.search(r'CPL=(\d)', t).group(1)) == 3 and g(r'FS =[0-9a-f]+ ([0-9a-f]+)') == teb: break
    cmd('cont'); time.sleep(0.07)
for a in A:
    b = a & ~0xFFFF; n = ''
    while b > 0x10000 and a - b < 0x2000000:
        w = rd(b, 16)
        if w and w[0] & 0xFFFF == 0x5A4D:
            e = rd(b + w[15], 32); x = rd(b + rd(b + w[15] + 0x78, 1)[0], 4) if rd(b + w[15] + 0x78, 1)[0] else []
            if len(x) == 4 and x[3]:
                nm = b''.join(struct.pack('<I', q) for q in rd(b + x[3], 8)); n = nm.split(b'\0')[0].decode('latin1')
            print('%x : module at %x size %x "%s"' % (a, b, rd(b + w[15] + 0x50, 1)[0], n)); break
        b -= 0x10000
    else: print('%x : nothing' % a)
cmd('cont')
