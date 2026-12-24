#!/usr/bin/env python3
"""cpu.py [SECS] - who used the processor in the last SECS seconds (default 15), grouped by program / VM"""
import os, sys, time, re, collections
T = float(sys.argv[1]) if len(sys.argv) > 1 else 15; H = os.sysconf('SC_CLK_TCK')
def snap():
    r = {}
    for p in os.listdir('/proc'):
        if not p.isdigit(): continue
        try:
            s = open('/proc/%s/stat' % p).read(); f = s[s.rindex(')') + 2:].split(); c = open('/proc/%s/cmdline' % p, 'rb').read().replace(b'\0', b' ').decode(errors='replace')
            r[p] = (int(f[11]) + int(f[12]), int(f[13]) + int(f[14]), c or s[s.index('('):s.rindex(')') + 1], os.readlink('/proc/%s/cwd' % p) if os.path.exists('/proc/%s/cwd' % p) else '')
        except OSError: pass
    return r
a = snap(); time.sleep(T); b = snap(); g = collections.Counter()
for p, (t, ct, c, d) in b.items():
    q = a.get(p, (0 if p not in a else a[p][0], 0, '', ''))
    u = t - q[0]
    if u <= 0: continue
    m = re.search(r'file=/home/claude/vm/([^/,]+)', c) or re.search(r'file=([^,]+)', c)
    w = re.search(r'/home/claude/(?:wt|out|vm)/([a-z0-9]+)', c + ' ' + d) or re.search(r'/tmp/([a-z0-9]+)/', c + ' ' + d)
    k = ('VM ' + m.group(1)) if 'qemu-system' in c and m else '%s [%s]' % (os.path.basename(c.split(' ')[0])[:22] + (' ' + os.path.basename(c.split(' ')[1])[:22] if len(c.split(' ')) > 1 and 'python' in c.split(' ')[0] else ''), w.group(1) if w else '-')
    g[k] += u
tot = sum(g.values())
print('used %.0f%% of %d cores (load %s)' % (tot / H / T * 100 / os.cpu_count(), os.cpu_count(), open('/proc/loadavg').read().split()[0]))
for k, v in g.most_common(16): print('%5.1f%%  %s' % (v / H / T * 100, k))
