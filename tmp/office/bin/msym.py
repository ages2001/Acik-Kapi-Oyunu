#!/usr/bin/env python3
"""msym.py MAP OFFSET... : function names in REXSHIM for offsets from the module's base"""
import sys, re, bisect
s = []; mod = '?'
B = 0x400000
for ln in open(sys.argv[1], errors='replace'):
    m = re.match(r'^BEGTEXT\s+CODE\s+AUTO\s+([0-9a-f]{8})', ln)
    if m: B = int(m[1], 16) - 0x1000; break
for ln in open(sys.argv[1], errors='replace'):
    m = re.match(r'^Module: \S*?([^/]+)\(', ln)
    if m: mod = m[1]; continue
    m = re.match(r'^([0-9a-f]{8})[*+s]?\s+(\S+)', ln)
    if m and int(m[1], 16) >= B + 0x1000: s.append((int(m[1], 16) - B, m[2], mod))
s.sort(); A = [a for a, _, _ in s]
for o in sys.argv[2:]:
    v = int(o, 16); k = bisect.bisect_right(A, v) - 1; print(o, s[k][2], s[k][1], '+%x' % (v - s[k][0]))
