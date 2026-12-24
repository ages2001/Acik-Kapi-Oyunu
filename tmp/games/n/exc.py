"""exc.py PIDHEX LO HI : exception records and CONTEXTs left on a stack (from /tmp/games/ram.bin, as frz.py made it)"""
import sys, struct, io, contextlib
a = sys.argv; lo, hi = int(a[2], 16), int(a[3], 16)
src = open('/tmp/games/bin/frz.py').read().split("live = set()")[0]; sys.argv = ['frz.py', a[1], 'x']
with contextlib.redirect_stdout(io.StringIO()): exec(src)
b = b''
for p in range(lo, hi, 4096): b += mem(p, 4096) or b'\0' * 4096
w = struct.unpack('<%dI' % (len(b) // 4), b)
for i in range(len(w) - 24):
    if w[i] in (0xC0000005, 0x80000003, 0xC0000094, 0xC000001D, 0xC00000FD) and w[i + 4] <= 15 and (w[i + 3] >= 0x10000):
        print('%x: exception %x at %08x %s params %d: %s' % (lo + i * 4, w[i], w[i + 3], where(w[i + 3]), w[i + 4], ' '.join('%x' % x for x in w[i + 5:i + 7])))
    if w[i] in (0x10007, 0x1001F, 0x1003F, 0x10017) and i + 0xCC // 4 < len(w):
        c = w[i:]; n = dict(edi=0x9C, esi=0xA0, ebx=0xA4, edx=0xA8, ecx=0xAC, eax=0xB0, ebp=0xB4, eip=0xB8, esp=0xC4)
        print('%x: context %s | %s' % (lo + i * 4, ' '.join('%s=%08x' % (k, c[v // 4]) for k, v in n.items()), where(c[0xB8 // 4])))
        sp = c[0xC4 // 4]
        if lo <= sp < hi: print('   stack:', ', '.join('+%x %s' % (k, where(struct.unpack_from('<I', b, sp - lo + k)[0]) or '%x' % struct.unpack_from('<I', b, sp - lo + k)[0]) for k in range(0, 0xA0, 4)))
