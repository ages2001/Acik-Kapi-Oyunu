#!/usr/bin/env python3
"""mkowner.py - the project line of the source files: RetroExtender belongs to the
Retro Driver Consortium; its initial development is by ages2001.

    python3 tools/mkowner.py        (from the root; safe to run again after a merge)
"""
import re, subprocess, sys
RDC = 'Retro Driver Consortium'
skip = re.compile(r'^(bin/|graphify-out/|docs/img/|CHANGELOG\.md|runtime/(fatnt|fatwin|winsimd)/|tools/mkowner\.py|tools/osexp/)')
n = 0
for f in subprocess.run(['git', 'ls-files'], capture_output=True, text=True).stdout.splitlines():
    if skip.match(f): continue
    try: b = open(f, 'rb').read()
    except OSError: continue
    if b'ages2001' not in b or b'\0' in b: continue
    o = b
    s = b.decode('utf-8', 'surrogateescape')
    s = re.sub(r'Copyright \(C\) 2026 ages2001', 'Copyright (C) 2026 %s; initial development by @@' % RDC, s)
    s = re.sub(r'(?<!development )by ages2001', 'by the %s (initial development: @@)' % RDC, s)
    s = re.sub(r'RetroExtender \(ages2001\)', 'RetroExtender (%s; initial development: @@)' % RDC, s)
    s = re.sub(r'("CompanyName",\s*)"ages2001"', r'\1"%s"' % RDC, s)
    s = re.sub(r'^(Publisher=)ages2001', r'\1' + RDC, s, flags=re.M)
    s = s.replace('<PublisherDisplayName>ages2001<', '<PublisherDisplayName>%s<' % RDC).replace('"ages2001 / RetroExtender"', '"%s"' % RDC)
    s = s.replace('@@', 'ages2001')
    b = s.encode('utf-8', 'surrogateescape')
    if b != o: open(f, 'wb').write(b); n += 1
print(n, 'files')
