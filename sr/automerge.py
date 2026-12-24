#!/usr/bin/env python3
"""automerge.py - (in a worktree with merge conflicts) resolves what is generated or a plain list:
  include/rexbulk.h, src/shim/shimgen*.c, tools/bulkskip.txt, bin/*: ours (mkstubs/mkbulk/build write them again)
  build/build.sh: the list of test programs: both sides' names
prints the files that still need a person"""
import re, subprocess
def sh(*a): return subprocess.run(a, capture_output=True, text=True).stdout
rx = re.compile(r'<<<<<<< [^\n]*\n(.*?)=======\n(.*?)>>>>>>> [^\n]*\n', re.S)
left = []
for f in sh('git', 'diff', '--name-only', '--diff-filter=U').split():
    if f.startswith('bin/'): subprocess.run(['git', 'checkout', '--ours', '--', f]); subprocess.run(['git', 'add', f]); continue
    s = open(f, encoding='latin1').read()
    if f in ('include/rexbulk.h', 'tools/bulkskip.txt') or re.match(r'src/shim/shimgen', f): s = rx.sub(lambda m: m[1], s)
    elif f == 'build/build.sh':
        def j(m):
            a, b = m[1], m[2]; la = re.search(r'^( *for t in )(.*?)(; do\n)', a, re.M); lb = re.search(r'^( *for t in )(.*?)(; do\n)', b, re.M)
            if not la or not lb: return m[0]
            na, nb = la[2].split(), lb[2].split(); n = na + [x for x in nb if x not in na]
            r = a.replace(la[0], la[1] + ' '.join(n) + la[3])
            ra, rb = r[r.index('; do\n') + 5:], b[b.index('; do\n') + 5:]
            if ra != rb:                                   # the "local cl=" line: every condition of both
                ca = [x.strip() for x in ra.strip().split(';') if x.strip()]; cb = [x.strip() for x in rb.strip().split(';') if x.strip()]
                have = set(ca); extra = [x for x in cb if x not in have]
                if extra: print('build.sh: look at the cl= line, extra:', extra)
            return r
        s = rx.sub(j, s)
    if '<<<<<<<' in s: left.append(f); continue
    open(f, 'w', encoding='latin1').write(s); subprocess.run(['git', 'add', f])
print('left:', left)
