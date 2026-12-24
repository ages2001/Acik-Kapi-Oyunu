"""a 4x4 order in which every beginning is spread evenly AND over the four grids a picture at half size is taken from"""
import math, random, itertools
random.seed(5)
pos = [(x, y) for y in range(4) for x in range(4)]
def low(S):                                      # energy of a pattern (with period 4) at its waves, long waves count more
    e = 0
    for u in range(-2, 2):
        for v in range(-2, 2):
            if (u, v) == (0, 0): continue
            c = sum(math.cos(math.pi / 2 * (u * x + v * y)) for x, y in S); s = sum(math.sin(math.pi / 2 * (u * x + v * y)) for x, y in S)
            e += (c * c + s * s) * math.exp(-1.1 * (u * u + v * v))
    return e
def half(S):                                     # how unevenly it lies on the four grids
    n = [0] * 4
    for x, y in S: n[(y & 1) * 2 + (x & 1)] += 1
    m = len(S) / 4; return sum((k - m) ** 2 for k in n)
def cost(o, w):
    t = 0
    for n in range(1, 16):
        S = o[:n]; t += low(S) + w * half(S)
    return t
bay = [0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5]; b = [None] * 16
for i, k in enumerate(bay): b[k] = pos[i]
print('bayer: waves %.1f grids %.1f' % (cost(b, 0), sum(half(b[:n]) for n in range(1, 16))))
for w in (0.3, 1, 3):
    best = None
    for r in range(6):
        o = pos[:]; random.shuffle(o); c = cost(o, w); T = 6.0
        while T > 0.02:
            i, j = random.sample(range(16), 2); o[i], o[j] = o[j], o[i]; d = cost(o, w)
            if d < c or random.random() < math.exp((c - d) / T): c = d
            else: o[i], o[j] = o[j], o[i]
            T *= 0.9985
        if best is None or c < best[0]: best = (c, o[:])
    o = best[1]; m = [0] * 16
    for k, (x, y) in enumerate(o): m[y * 4 + x] = k
    print('w=%.1f: waves %.1f grids %.1f  %s' % (w, cost(o, 0), sum(half(o[:n]) for n in range(1, 16)), m))
