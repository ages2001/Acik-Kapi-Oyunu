#!/usr/bin/env python3
# mkicon.py OUT.ico : the PSE36NT icon (a memory module with an arrow up: RAM above 4 GB),
# 32x32 and 16x16, 16 colours (the VGA palette), so that it looks the same on NT 3.1's 16-colour
# displays. by the Retro Driver Consortium (initial development: ages2001), GPL-2.0
import struct, sys
PAL = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(192,192,192),
       (128,128,128),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
K, G, Y, N, S, D, L, W, C, B = 0, 2, 11, 4, 7, 8, 10, 15, 14, 12

def draw(n):
    px = [[None] * n for _ in range(n)]          # None: transparent
    def rect(x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                if 0 <= x < n and 0 <= y < n: px[y][x] = c
    if n == 32:
        rect(1, 14, 30, 27, K)                    # module outline
        rect(2, 15, 29, 26, G)                    # board
        rect(2, 15, 29, 15, L)                    # light edge
        for x0 in (4, 11, 18, 25):                # chips
            rect(x0, 17, x0 + 4, 22, K)
            rect(x0 + 1, 18, x0 + 3, 18, D)
        rect(14, 24, 15, 26, K)                   # key notch
        for x in range(3, 29, 2):                 # contacts
            if x not in (13, 15): rect(x, 24, x, 26, Y)
        # arrow up, cyan with a white highlight: "above 4 GB"
        rect(13, 1, 18, 1, K)
        for i in range(6):                        # head
            rect(15 - i, 2 + i, 16 + i, 2 + i, C)
            px[2 + i][14 - i] = K; px[2 + i][17 + i] = K
        rect(9, 8, 22, 8, K)
        rect(13, 8, 18, 12, C); rect(12, 8, 12, 12, K); rect(19, 8, 19, 12, K)
        rect(14, 3, 15, 10, W)                    # highlight
        rect(12, 13, 19, 13, K)
    else:
        rect(0, 7, 15, 14, K)
        rect(1, 8, 14, 13, G)
        for x0 in (2, 6, 10): rect(x0, 9, x0 + 2, 11, K)
        for x in range(2, 14, 2): px[13][x] = Y
        for i in range(4):
            rect(7 - i, 1 + i, 8 + i, 1 + i, C)
        rect(6, 5, 9, 6, C)
        px[1][7] = W; px[2][7] = W
    return px

def dib(px):
    n = len(px)
    hdr = struct.pack('<IiiHHIIiiII', 40, n, n * 2, 1, 4, 0, 0, 0, 0, 16, 0)
    pal = b''.join(struct.pack('<BBBB', b, g, r, 0) for (r, g, b) in PAL)
    xor = b''; andm = b''
    rowx = (n * 4 + 31) // 32 * 4; rowa = (n + 31) // 32 * 4
    for y in range(n - 1, -1, -1):
        line = bytearray(rowx); m = bytearray(rowa)
        for x in range(n):
            c = px[y][x]
            if c is None: m[x // 8] |= 0x80 >> (x % 8); c = 0
            line[x // 2] |= (c << 4) if x % 2 == 0 else c
        xor += bytes(line); andm += bytes(m)
    return hdr + pal + xor + andm

imgs = [dib(draw(32)), dib(draw(16))]
out = struct.pack('<HHH', 0, 1, len(imgs)); off = 6 + 16 * len(imgs)
for d, n in zip(imgs, (32, 16)):
    out += struct.pack('<BBBBHHII', n, n, 16, 0, 1, 4, len(d), off); off += len(d)
open(sys.argv[1], 'wb').write(out + b''.join(imgs))
