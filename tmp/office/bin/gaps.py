#!/usr/bin/env python3
"""gaps.py TRACE [FROM [TO]] : the longest silences of a REX trace (ms ticks)"""
import re, sys
L = [l.rstrip('\n') for l in open(sys.argv[1], encoding='latin1') if l.startswith('[')]; a = int(sys.argv[2]) if len(sys.argv) > 2 else 0; b = int(sys.argv[3]) if len(sys.argv) > 3 else 1 << 40
T = [(int(m[1]), l) for l in L for m in [re.match(r'\[(\d+) pid', l)] if m and a <= int(m[1]) <= b]
g = sorted(((y[0] - x[0], x[0], x[1][:150], y[1][:150]) for x, y in zip(T, T[1:])), reverse=True)
print('%d lines, %.0f s' % (len(T), (T[-1][0] - T[0][0]) / 1000))
for x in g[:int(__import__('os').environ.get('N', '14'))]: print('%6.1f s at %d\n     %s\n     %s' % (x[0] / 1000, x[1], x[2], x[3]))
print('silences over 2 s: %.0f s' % (sum(x[0] for x in g if x[0] > 2000) / 1000))
