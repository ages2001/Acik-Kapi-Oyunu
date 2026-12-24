#!/usr/bin/env python3
"""gluecheck.py FILE... : string literals in a list that C joins because the comma between them is missing"""
import re, sys
bad = 0
for f in sys.argv[1:]:
    s = open(f, encoding='latin1').read()
    t = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m[0]), s, flags=re.S)
    for m in re.finditer(r'"([^"\n]*)"(\s+)"([^"\n]*)"', t):
        a, b = m[1], m[3]
        if re.fullmatch(r'[A-Za-z_?@][\w?@$.-]*', a) and re.fullmatch(r'[A-Za-z_?@][\w?@$.-]*', b):
            print('%s:%d  "%s" "%s"' % (f, t.count('\n', 0, m.start()) + 1, a, b)); bad += 1
print(bad, 'joined names'); sys.exit(bad != 0)
